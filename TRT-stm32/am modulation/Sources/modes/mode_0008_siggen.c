#include "mode_selector.h"

#if ACTIVE_MODE == MODE_0008_SIGGEN
// @mode-description: Signal generator (experimental, NUCLEO-L476RG): sine, square or triangle on DAC1 (PA4), rotary encoder sets frequency, its button selects the waveform.

// Signal generator. A 64-sample waveform table is played circularly by DMA into DAC1 channel 1; TIM6
// triggers every sample, so the output frequency is set only by the TIM6 reload value and the CPU is
// not involved. The encoder is read by TIM2's hardware encoder interface (no polling, no lost steps).

// ==========================================================
// PIN CONFIGURATION  (NUCLEO-L476RG, change here)
// ==========================================================

// DAC output:        PA4  (A2, DAC1_OUT1)  fixed by the DAC peripheral
// Encoder A:         PA0  (A0, TIM2_CH1, AF1)
// Encoder B:         PA1  (A1, TIM2_CH2, AF1)
// Encoder button:    PB0  (A3, to GND, internal pull-up)
//
// Not usable here (TRT-Core): PA2/PA3 USART2, PB3/PB4/PB5/PB10 HWID, PB8/PB9 I2C chain, PA5 LD2.
// Encoder A/B must stay on TIM2 channel 1 / 2 pins (PA0/PA1, or PA5/PB3 which are taken).

#define PIN_DAC_PORT   0U
#define PIN_DAC_NUM    4U
#define PIN_ENC_A_PORT 0U
#define PIN_ENC_A_NUM  0U
#define PIN_ENC_B_PORT 0U
#define PIN_ENC_B_NUM  1U
#define PIN_ENC_AF     1U
#define PIN_BTN_PORT   1U
#define PIN_BTN_NUM    0U

// Settings
#define FREQ_MIN_HZ        10U     // limit: TIM6 reload must fit 16 bits (>= 4 Hz)
#define FREQ_MAX_HZ        2000U
#define FREQ_STEP_HZ       10U     // per encoder detent
#define FREQ_START_HZ      100U
#define COUNTS_PER_DETENT  4       // TIM2 counts (x4 decoding) per encoder click
#define BUTTON_DEBOUNCE_US 20000U

#include <stdint.h>
#include "mode.h"
#include "mode_time.h"
#include "mode_l476.h"

#define SAMPLES      64U
#define TIM_CLK_HZ   16000000U     // HSI16, APB1 not divided
#define DAC_BASE     0x40007400U
#define DAC_CR       REG32(DAC_BASE + 0x00U)
#define DAC_DHR12R1_ADDR (DAC_BASE + 0x08U)

enum { WAVE_SINE, WAVE_SQUARE, WAVE_TRIANGLE, WAVE_COUNT };

const char mode_name[] = "mode_0008_siggen";

static const uint16_t sine[SAMPLES] = {
    2048, 2248, 2447, 2642, 2831, 3013, 3185, 3346, 3495, 3630, 3750, 3853, 3939, 4007, 4056, 4085,
    4095, 4085, 4056, 4007, 3939, 3853, 3750, 3630, 3495, 3346, 3185, 3013, 2831, 2642, 2447, 2248,
    2048, 1847, 1648, 1453, 1264, 1082, 910, 749, 600, 465, 345, 242, 156, 88, 39, 10,
    0, 10, 39, 88, 156, 242, 345, 465, 600, 749, 910, 1082, 1264, 1453, 1648, 1847};

static uint16_t wave_buf[SAMPLES];
static uint32_t freq_hz = FREQ_START_HZ;
static uint32_t waveform;
static uint32_t enc_last;

static void fill_wave(uint32_t kind)
{
    for (uint32_t i = 0; i < SAMPLES; ++i)
    {
        if (kind == WAVE_SINE)
            wave_buf[i] = sine[i];
        else if (kind == WAVE_SQUARE)
            wave_buf[i] = (i < SAMPLES / 2U) ? 4095U : 0U;
        else
            wave_buf[i] = (uint16_t)((i < SAMPLES / 2U ? i : SAMPLES - i) * 4095U / (SAMPLES / 2U));
    }
}

static void set_frequency(uint32_t hz)
{
    TIM_ARR(TIM6_BASE) = TIM_CLK_HZ / (SAMPLES * hz) - 1U;  // ARPE: takes effect at the next update
}

void mode_init(void)
{
    gpio_config(PIN_DAC_PORT, PIN_DAC_NUM, GPIO_ANALOG, 0, GPIO_NOPULL);
    gpio_config(PIN_ENC_A_PORT, PIN_ENC_A_NUM, GPIO_AF, PIN_ENC_AF, GPIO_PULLUP);
    gpio_config(PIN_ENC_B_PORT, PIN_ENC_B_NUM, GPIO_AF, PIN_ENC_AF, GPIO_PULLUP);
    gpio_config(PIN_BTN_PORT, PIN_BTN_NUM, GPIO_IN, 0, GPIO_PULLUP);

    fill_wave(waveform);

    // TIM2: quadrature encoder, both inputs filtered, 32-bit free-running count.
    RCC_APB1ENR1 |= (1U << 0) | (1U << 4) | (1U << 29);  // TIM2, TIM6, DAC1
    TIM_CCMR1(TIM2_BASE) = (1U << 0) | (1U << 8) | (0xAU << 4) | (0xAU << 12);  // CC1S=CC2S=TI, filter
    TIM_CCER(TIM2_BASE) = (1U << 0) | (1U << 4);
    TIM_SMCR(TIM2_BASE) = 3U;                                                  // encoder mode 3
    TIM_ARR(TIM2_BASE) = 0xFFFFFFFFU;
    TIM_CR1(TIM2_BASE) = 1U;
    enc_last = TIM_CNT(TIM2_BASE);

    // DMA1 channel 3 (request 6 = DAC1_CH1): wave_buf -> DAC_DHR12R1, circular, 16 bit.
    RCC_AHB1ENR |= (1U << 0);
    DMA1_CCR(3) = 0U;
    DMA1_CSELR = (DMA1_CSELR & ~(0xFU << 8)) | (6U << 8);
    DMA1_CPAR(3) = DAC_DHR12R1_ADDR;
    DMA1_CMAR(3) = (uint32_t)(uintptr_t)wave_buf;
    DMA1_CNDTR(3) = SAMPLES;
    DMA1_CCR(3) = (1U << 0) | (1U << 4) | (1U << 5) | (1U << 7) | (1U << 8) | (1U << 10) | (1U << 12);

    // TIM6 update -> TRGO -> DAC trigger, one sample per update. TSEL1 = 0 is TIM6_TRGO.
    TIM_PSC(TIM6_BASE) = 0U;
    TIM_CR1(TIM6_BASE) = (1U << 7);                 // ARPE
    set_frequency(freq_hz);
    TIM_EGR(TIM6_BASE) = 1U;                        // load the reload value now
    TIM_CR2(TIM6_BASE) = (2U << 4);                 // MMS = update
    DAC_CR = (1U << 0) | (1U << 2) | (1U << 12);    // EN1, TEN1 (TSEL1 = TIM6), DMAEN1
    TIM_CR1(TIM6_BASE) |= 1U;
}

void mode_loop(void)
{
    // Frequency: encoder detents since the last call.
    const uint32_t now_count = TIM_CNT(TIM2_BASE);
    const int32_t detents = (int32_t)(now_count - enc_last) / COUNTS_PER_DETENT;
    if (detents != 0)
    {
        enc_last += (uint32_t)(detents * COUNTS_PER_DETENT);
        int32_t f = (int32_t)freq_hz + detents * (int32_t)FREQ_STEP_HZ;
        if (f < (int32_t)FREQ_MIN_HZ) f = (int32_t)FREQ_MIN_HZ;
        if (f > (int32_t)FREQ_MAX_HZ) f = (int32_t)FREQ_MAX_HZ;
        freq_hz = (uint32_t)f;
        set_frequency(freq_hz);
    }

    // Waveform: debounced press of the encoder button (active low).
    static uint32_t stable_since_us;
    static uint8_t stable_level = 1, raw_level = 1;
    const uint32_t now = mode_time_us();
    const uint8_t level = (uint8_t)gpio_read(PIN_BTN_PORT, PIN_BTN_NUM);
    if (level != raw_level)
    {
        raw_level = level;
        stable_since_us = now;
    }
    else if (level != stable_level && (uint32_t)(now - stable_since_us) >= BUTTON_DEBOUNCE_US)
    {
        stable_level = level;
        if (level == 0U)
        {
            waveform = (waveform + 1U) % WAVE_COUNT;
            fill_wave(waveform);
        }
    }
}

#endif /* MODE_0008_SIGGEN */
