#include "mode_selector.h"

#if ACTIVE_MODE == MODE_0009_NEOPIXEL
// @mode-description: NeoPixel matrix controller (experimental, NUCLEO-L476RG): WS2812 matrix on PA8 driven by TIM1 + DMA, configurable size and brightness, cycling patterns (solid, rainbow, chase, breathe).

// WS2812 timing comes from hardware: TIM1 runs a 800 kHz PWM (1.25 us per bit at 16 MHz) and DMA copies one
// compare value per bit (6 ticks = 0, 13 ticks = 1) from a RAM buffer, so the CPU never bit-bangs and
// mode_loop() only renders a frame (a few hundred microseconds) while the DMA is idle. TRT stays responsive.

// ==========================================================
// PIN CONFIGURATION  (NUCLEO-L476RG, change here)
// ==========================================================

// NeoPixel data:  PA8  (D7, TIM1_CH1, AF1) -> DIN of the matrix, via 330 ohm; the matrix needs 5 V
//                 (use a 3.3 V -> 5 V level shifter, or power the matrix from 3.7-4 V) and a common GND.
//
// The output must be a TIM1_CH1 pin (PA8 only on this package; PE9 is not on the Nucleo header).
// Not usable here (TRT-Core): PA2/PA3 USART2, PB3/PB4/PB5/PB10 HWID, PB8/PB9 I2C chain, PA5 LD2.

#define PIN_DATA_PORT  0U
#define PIN_DATA_NUM   8U
#define PIN_DATA_AF    1U

// Settings
#define MATRIX_WIDTH      8U      // LEDs per row
#define MATRIX_HEIGHT     8U      // rows
#define MATRIX_SERPENTINE 1       // 1: odd rows wired right-to-left (common matrix panels), 0: all left-to-right
#define BRIGHTNESS        32U     // 0..255 global scale (64 LEDs at full white draw ~3.8 A)
#define FRAME_PERIOD_MS   30U
#define PATTERN_SECONDS   4U      // each pattern runs this long, then the next starts

#include <stdint.h>
#include "mode.h"
#include "mode_time.h"
#include "mode_l476.h"

#define NUM_LEDS      (MATRIX_WIDTH * MATRIX_HEIGHT)
#define RESET_SLOTS   64U          // zero slots after the data: 64 x 1.25 us = 80 us low (latch > 50 us)
#define BUF_WORDS     (NUM_LEDS * 24U + RESET_SLOTS)
#define T_PERIOD      20U          // 1.25 us at 16 MHz
#define T0H           6U           // 0.375 us
#define T1H           13U          // 0.81 us
#define DMA_CH        2U           // DMA1 channel 2 = TIM1_CH1 request (request 7)

_Static_assert(NUM_LEDS >= 1U && NUM_LEDS <= 1024U, "matrix size out of range");

const char mode_name[] = "mode_0009_neopixel";

static uint16_t bit_buf[BUF_WORDS];
static uint32_t frame_count;
static uint32_t last_frame_us;
static uint32_t pattern_start_us;
static uint32_t pattern;

enum { PAT_SOLID, PAT_RAINBOW, PAT_CHASE, PAT_BREATHE, PAT_COUNT };

static uint32_t scale(uint32_t v, uint32_t s)
{
    return (v * s) / 255U;
}

// Pixel (x, y) -> LED index along the data chain.
static uint32_t led_index(uint32_t x, uint32_t y)
{
    if (MATRIX_SERPENTINE && (y & 1U))
        x = MATRIX_WIDTH - 1U - x;
    return y * MATRIX_WIDTH + x;
}

static void put_led(uint32_t index, uint32_t r, uint32_t g, uint32_t b, uint32_t level)
{
    const uint32_t grb = (scale(g, level) << 16) | (scale(r, level) << 8) | scale(b, level);
    uint16_t *w = &bit_buf[index * 24U];
    for (uint32_t i = 0; i < 24U; ++i)
        w[i] = (grb & (0x800000UL >> i)) ? T1H : T0H;
}

// Colour wheel, pos 0..255: red -> green -> blue -> red.
static void wheel(uint32_t pos, uint32_t *r, uint32_t *g, uint32_t *b)
{
    pos &= 255U;
    if (pos < 85U) { *r = 255U - pos * 3U; *g = pos * 3U; *b = 0U; }
    else if (pos < 170U) { pos -= 85U; *r = 0U; *g = 255U - pos * 3U; *b = pos * 3U; }
    else { pos -= 170U; *r = pos * 3U; *g = 0U; *b = 255U - pos * 3U; }
}

static void render(uint32_t t)  // t: frame counter within the pattern
{
    uint32_t r, g, b;
    for (uint32_t y = 0; y < MATRIX_HEIGHT; ++y)
    {
        for (uint32_t x = 0; x < MATRIX_WIDTH; ++x)
        {
            const uint32_t i = led_index(x, y);
            r = g = b = 0U;
            uint32_t level = BRIGHTNESS;
            switch (pattern)
            {
            case PAT_SOLID:    // basic colours: red, green, blue, white, one per second
                switch ((t * FRAME_PERIOD_MS / 1000U) & 3U)
                {
                case 0: r = 255U; break;
                case 1: g = 255U; break;
                case 2: b = 255U; break;
                default: r = g = b = 255U; break;
                }
                break;
            case PAT_RAINBOW:  // diagonal rainbow scrolling
                wheel((x + y) * 256U / (MATRIX_WIDTH + MATRIX_HEIGHT) + t * 3U, &r, &g, &b);
                break;
            case PAT_CHASE:    // one white pixel runs along the chain, with a fading tail
            {
                const uint32_t head = (t / 2U) % NUM_LEDS;
                const uint32_t dist = (head + NUM_LEDS - i) % NUM_LEDS;
                if (dist < 6U)
                {
                    r = g = b = 255U;
                    level = BRIGHTNESS >> dist;
                }
                break;
            }
            default:           // breathe: blue, brightness ramps up and down
            {
                const uint32_t ph = (t * 4U) & 255U;
                level = scale(ph < 128U ? ph * 2U : (255U - ph) * 2U, BRIGHTNESS);
                b = 255U;
                break;
            }
            }
            put_led(i, r, g, b, level);
        }
    }
}

static int dma_busy(void)
{
    return (DMA1_CCR(DMA_CH) & 1U) && !(DMA1_ISR & (1U << (4U * (DMA_CH - 1U) + 1U)));  // enabled, TC not set
}

static void start_dma(void)
{
    DMA1_CCR(DMA_CH) = 0U;
    DMA1_IFCR = 0xFU << (4U * (DMA_CH - 1U));
    DMA1_CNDTR(DMA_CH) = BUF_WORDS;
    DMA1_CMAR(DMA_CH) = (uint32_t)(uintptr_t)bit_buf;
    // memory -> peripheral, 16 bit both sides, memory increment, high priority, enable
    DMA1_CCR(DMA_CH) = (1U << 0) | (1U << 4) | (1U << 7) | (1U << 8) | (1U << 10) | (2U << 12);
}

void mode_init(void)
{
    gpio_config(PIN_DATA_PORT, PIN_DATA_NUM, GPIO_AF, PIN_DATA_AF, GPIO_NOPULL);
    GPIO_REG(PIN_DATA_PORT, 0x08U) |= (3UL << (2U * PIN_DATA_NUM));  // very high speed: sharp edges

    // The tail of the buffer stays 0 = low for the latch; data words are filled by render().
    RCC_APB2ENR |= (1U << 11);   // TIM1
    RCC_AHB1ENR |= (1U << 0);    // DMA1

    DMA1_CSELR = (DMA1_CSELR & ~(0xFU << (4U * (DMA_CH - 1U)))) | (7U << (4U * (DMA_CH - 1U)));
    DMA1_CPAR(DMA_CH) = TIM1_BASE + 0x34U;  // TIM1_CCR1

    TIM_PSC(TIM1_BASE) = 0U;
    TIM_ARR(TIM1_BASE) = T_PERIOD - 1U;
    TIM_CCR1(TIM1_BASE) = 0U;                          // line low
    TIM_CCMR1(TIM1_BASE) = (6U << 4) | (1U << 3);      // PWM mode 1, preload
    TIM_CCER(TIM1_BASE) = (1U << 0);
    TIM_BDTR(TIM1_BASE) = (1U << 15);                  // MOE: TIM1 is an advanced timer
    TIM_DIER(TIM1_BASE) = (1U << 9);                   // CC1 DMA request
    TIM_CR1(TIM1_BASE) = (1U << 7);                    // ARPE
    TIM_EGR(TIM1_BASE) = 1U;
    TIM_CR1(TIM1_BASE) |= 1U;

    last_frame_us = pattern_start_us = mode_time_us();
}

void mode_loop(void)
{
    const uint32_t now = mode_time_us();
    if ((uint32_t)(now - last_frame_us) < FRAME_PERIOD_MS * 1000U || dma_busy())
        return;
    last_frame_us = now;

    if ((uint32_t)(now - pattern_start_us) >= PATTERN_SECONDS * 1000000U)
    {
        pattern_start_us = now;
        pattern = (pattern + 1U) % PAT_COUNT;
        frame_count = 0;
    }
    render(frame_count++);
    start_dma();
}

#endif /* MODE_0009_NEOPIXEL */
