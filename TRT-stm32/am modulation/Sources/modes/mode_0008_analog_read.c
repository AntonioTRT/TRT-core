#include "mode_selector.h"

#if ACTIVE_MODE == MODE_0008_ANALOG_READ
// @mode-description: Continuously reads analog input A0 (PA0, 12-bit ADC); `trt board read <address> A0` reports it.

#include <stdint.h>
#include "mode.h"
#include "stm32_soc.h"
#include "trt_runtime.h"

// Reads Arduino-header A0 = PA0 continuously with the ADC (one conversion started per mode_loop(), never
// waiting for it) and keeps the latest result in analog_a0_value: 12 bits, 0..4095 for 0..3.3 V (VDDA).
// The value is published to TRT-Core, so the ANALOG_READ query (0x000C) answers with it.
//
// Mode ID 0008 = the daughter board whose ID pins read 1000 (HWID 8, a family the HWID table still lists
// as reserved). `trt board update` installs this mode on such a board; `trt boards` then shows MATCH.
//
// NUCLEO-L073RZ (RM0367): PA0 = ADC_IN0.  NUCLEO-L476RG (RM0351): PA0 = ADC1_IN5.

volatile int analog_a0_value = 0;

const char mode_name[] = "mode_0008_analog_read";

#define GPIOA_MODER (*(volatile uint32_t *)(TRT_GPIOA_BASE + 0x00U))
#define PA0_ANALOG  (3U << 0)

#define ADC_ISR_ADRDY   (1U << 0)
#define ADC_ISR_EOC     (1U << 2)
#define ADC_CR_ADEN     (1U << 0)
#define ADC_CR_ADSTART  (1U << 2)
#define ADC_CR_ADVREGEN (1U << 28)
#define ADC_CR_ADCAL    (1U << 31)

#if defined(TRT_BOARD_L476RG)
#define RCC_AHB2ENR      (*(volatile uint32_t *)0x4002104CU)
#define RCC_AHB2ENR_ADC  (1U << 13)
#define GPIOA_ASCR       (*(volatile uint32_t *)(TRT_GPIOA_BASE + 0x2CU))  // analog switch to the ADC (L47x)
#define ADC_BASE         0x50040000U
#define ADC_CCR          (*(volatile uint32_t *)0x50040308U)
#define ADC_CCR_CKMODE_HCLK (1U << 16)                                     // synchronous, HCLK / 1 = 16 MHz
#define ADC_CR_DEEPPWD   (1U << 29)
#define ADC_SMPR1        (*(volatile uint32_t *)(ADC_BASE + 0x14U))
#define ADC_SQR1         (*(volatile uint32_t *)(ADC_BASE + 0x30U))
#define A0_CHANNEL       5U
#else
#define RCC_APB2ENR      (*(volatile uint32_t *)0x40021034U)
#define RCC_APB2ENR_ADC  (1U << 9)
#define ADC_BASE         0x40012400U
#define ADC_CFGR2        (*(volatile uint32_t *)(ADC_BASE + 0x10U))
#define ADC_CFGR2_CKMODE_PCLK_DIV2 (1U << 30)                              // synchronous, PCLK / 2 = 8 MHz
#define ADC_SMPR         (*(volatile uint32_t *)(ADC_BASE + 0x14U))
#define ADC_CHSELR       (*(volatile uint32_t *)(ADC_BASE + 0x28U))
#define A0_CHANNEL       0U
#endif

#define ADC_ISR (*(volatile uint32_t *)(ADC_BASE + 0x00U))
#define ADC_CR  (*(volatile uint32_t *)(ADC_BASE + 0x08U))
#define ADC_DR  (*(volatile uint32_t *)(ADC_BASE + 0x40U))

// Bounded waits: a failing ADC must never stop TRT-Core (the mode then just reports 0).
#define ADC_WAIT_LOOPS 200000U

static uint8_t adc_ready;

static void short_delay(void)  // > 20 us at 16 MHz: ADC voltage regulator start-up time
{
    for (volatile uint32_t loop = 0; loop < 1000U; ++loop) {
    }
}

static int wait_set(uint32_t flag)
{
    for (uint32_t loop = 0; loop < ADC_WAIT_LOOPS; ++loop) {
        if ((ADC_ISR & flag) != 0U) {
            return 1;
        }
    }
    return 0;
}

static int wait_calibrated(void)
{
    for (uint32_t loop = 0; loop < ADC_WAIT_LOOPS; ++loop) {
        if ((ADC_CR & ADC_CR_ADCAL) == 0U) {
            return 1;
        }
    }
    return 0;
}

void mode_init(void)
{
    *(volatile uint32_t *)TRT_RCC_GPIO_EN_ADDR |= TRT_RCC_GPIOAEN;  // IOPENR (L073) / AHB2ENR (L476)
    GPIOA_MODER |= PA0_ANALOG;

#if defined(TRT_BOARD_L476RG)
    GPIOA_ASCR |= (1U << 0);
    RCC_AHB2ENR |= RCC_AHB2ENR_ADC;
    ADC_CCR = (ADC_CCR & ~(3U << 16)) | ADC_CCR_CKMODE_HCLK;
    ADC_CR = 0U;                       // leave deep power-down (reset value has DEEPPWD set)
    ADC_CR = ADC_CR_ADVREGEN;
    short_delay();
    ADC_SMPR1 = (ADC_SMPR1 & ~(7U << (3U * A0_CHANNEL))) | (7U << (3U * A0_CHANNEL));  // 640.5 cycles
    ADC_SQR1 = (A0_CHANNEL << 6);      // one conversion: channel 5
#else
    RCC_APB2ENR |= RCC_APB2ENR_ADC;
    ADC_CFGR2 = ADC_CFGR2_CKMODE_PCLK_DIV2;
    ADC_CR = ADC_CR_ADVREGEN;
    short_delay();
    ADC_SMPR = 7U;                     // 160.5 cycles
    ADC_CHSELR = (1U << A0_CHANNEL);   // channel 0
#endif

    ADC_CR |= ADC_CR_ADCAL;            // calibrate with the ADC disabled
    if (!wait_calibrated()) {
        return;
    }
    ADC_ISR = ADC_ISR_ADRDY;           // clear, then enable and wait until ready
    ADC_CR |= ADC_CR_ADEN;
    if (!wait_set(ADC_ISR_ADRDY)) {
        return;
    }
    adc_ready = 1;
    ADC_CR |= ADC_CR_ADSTART;          // first conversion

    trt_runtime_publish_analog(0, &analog_a0_value);  // A0 = input 0 of ANALOG_READ
}

void mode_loop(void)
{
    if (adc_ready && (ADC_ISR & ADC_ISR_EOC) != 0U) {
        analog_a0_value = (int)(ADC_DR & 0xFFFFU);  // reading DR clears EOC
        ADC_CR |= ADC_CR_ADSTART;                    // next conversion; read on a later pass
    }
}

#endif /* MODE_0008_ANALOG_READ */
