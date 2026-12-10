#include "mode_selector.h"

#if ACTIVE_MODE == MODE_0013_LEDCTL
// @mode-description: LED control (experimental, NUCLEO-L476RG): host commands led-on / led-off / led-pwm set the on-board LED LD2; the state survives software resets and is cleared by TRT reset or update.

// Reference implementation of a mode-specific TRT command. The host (trt board led-on 201, ...) sends
// MODE_COMMAND (0x0030) through the normal protocol and dispatcher; TRT-Core hands it to this mode, which
// drives the LED and answers ACK, DATA or NACK. No other mode answers 0x0030.

// ==========================================================
// PIN CONFIGURATION  (NUCLEO-L476RG, change here)
// ==========================================================

// LED output:  PA5 (LD2, TIM2_CH1, AF1), active high, driven by TIM2 PWM (0 % = off, 100 % = on).
//              A different pin must be a TIM2_CH1 pin (PA0, PA5 or PA15) with its AF number.

#define PIN_LED_PORT   0U
#define PIN_LED_NUM    5U
#define PIN_LED_AF     1U

// ==========================================================
// SUPPORTED COMMANDS  (MODE_COMMAND 0x0030, payload = mode ID 13, op [, arg])
// ==========================================================

// op 1 LED_ON      -> ACK, LED 100 %            CLI: trt board led-on ADDRESS
// op 2 LED_OFF     -> ACK, LED 0 %              CLI: trt board led-off ADDRESS
// op 3 LED_PWM, %  -> ACK, LED 0..100 %         CLI: trt board led-pwm ADDRESS PERCENT
// op 4 LED_STATUS  -> DATA: 1 byte, level 0..100  CLI: trt board led-status ADDRESS
// op 5 RESET       -> ACK, saved state cleared, LED off, MCU reboots ~30 ms later   CLI: trt board reset ADDRESS
// Errors: NACK invalid argument (unknown op, bad length, percent > 100); NACK unsupported command when the
// HWID read from the hardware is not 13 (MISMATCH) or the payload names another mode.
//
// PERSISTENCE: the level is kept in RTC backup registers BKP0R/BKP1R (magic + level + complement). They
// survive software resets and the NRST button, not a power loss (VBAT = VDD on the Nucleo, so no battery).
// A reflash does not clear them, so while the HWID is not 13 this mode clears the saved state (and the LED
// goes off): `trt board update` runs only on a MISMATCH, so the update always finds the state cleared.
// Default (nothing saved, after power-up, TRT reset or update): LED off. Writes happen only on a command.

#include <stdint.h>
#include "mode.h"
#include "mode_time.h"
#include "mode_l476.h"

#define MODE_ID        MODE_0013_LEDCTL
#define OP_LED_ON      1U
#define OP_LED_OFF     2U
#define OP_LED_PWM     3U
#define OP_LED_STATUS  4U
#define OP_RESET       5U

#define PWR_CR1        REG32(0x40007000U)
#define RTC_BKP0R      REG32(0x40002850U)
#define RTC_BKP1R      REG32(0x40002854U)
#define BKP_MAGIC      0x4C454443UL   // "LEDC"
#define SCB_AIRCR      REG32(0xE000ED0CU)
#define PWM_STEPS      1000U          // TIM2: 1 MHz / 1000 = 1 kHz, 0.1 % steps
#define REBOOT_DELAY_US 30000U         // lets the ACK leave the UART before the MCU resets

const char mode_name[] = "mode_0013_ledctl";

static uint8_t level;              // 0..100
static uint8_t active;             // HWID matches: commands accepted
static uint8_t reboot_pending;
static uint32_t reboot_at_us;

static void apply(uint8_t percent)
{
    level = percent;
    TIM_CCR1(TIM2_BASE) = (uint32_t)percent * (PWM_STEPS / 100U);  // 100 % = ARR + 1: constantly high
}

static void save(void)
{
    RTC_BKP1R = (uint32_t)level | ((uint32_t)(level ^ 0xFFU) << 8);
    RTC_BKP0R = BKP_MAGIC;
}

static void clear_saved(void)
{
    RTC_BKP0R = 0U;
    RTC_BKP1R = 0U;
}

static uint8_t load(void)  // saved level, 0 (off) when nothing valid is stored
{
    const uint32_t v = RTC_BKP1R;
    const uint32_t lv = v & 0xFFU;
    if (RTC_BKP0R == BKP_MAGIC && ((v >> 8) & 0xFFU) == (lv ^ 0xFFU) && lv <= 100U)
        return (uint8_t)lv;
    return 0U;
}

static uint8_t command(const uint8_t *payload, uint8_t length, uint8_t *reply, uint8_t *reply_length)
{
    if (payload[0] != MODE_ID || !active || trt_runtime_hwid() != MODE_ID)
        return TRT_MODE_CMD_UNAVAILABLE;  // not for this mode, or MISMATCH: do nothing
    const uint8_t op = (length > 1U) ? payload[1] : 0U;
    switch (op)
    {
    case OP_LED_ON:
    case OP_LED_OFF:
    case OP_LED_STATUS:
    case OP_RESET:
        if (length != 2U)
            return TRT_MODE_CMD_INVALID;
        break;
    case OP_LED_PWM:
        if (length != 3U || payload[2] > 100U)
            return TRT_MODE_CMD_INVALID;
        break;
    default:
        return TRT_MODE_CMD_INVALID;
    }

    switch (op)
    {
    case OP_LED_ON:  apply(100U); save(); break;
    case OP_LED_OFF: apply(0U);   save(); break;
    case OP_LED_PWM: apply(payload[2]); save(); break;
    case OP_LED_STATUS:
        reply[0] = level;
        *reply_length = 1U;
        break;
    default:  // OP_RESET: explicit TRT reset = default state, then reboot
        clear_saved();
        apply(0U);
        reboot_pending = 1U;
        reboot_at_us = mode_time_us() + REBOOT_DELAY_US;
        break;
    }
    return TRT_MODE_CMD_OK;
}

void mode_init(void)
{
    RCC_APB1ENR1 |= (1U << 0) | (1U << 10) | (1U << 28);  // TIM2, RTC APB (backup registers), PWR
    (void)RCC_APB1ENR1;
    PWR_CR1 |= (1U << 8);                                  // DBP: backup domain writable

    gpio_config(PIN_LED_PORT, PIN_LED_NUM, GPIO_AF, PIN_LED_AF, GPIO_NOPULL);
    TIM_PSC(TIM2_BASE) = 15U;                              // 16 MHz / 16 = 1 MHz
    TIM_ARR(TIM2_BASE) = PWM_STEPS - 1U;
    TIM_CCR1(TIM2_BASE) = 0U;
    TIM_CCMR1(TIM2_BASE) = (6U << 4) | (1U << 3);          // PWM mode 1, preload
    TIM_CCER(TIM2_BASE) = 1U;
    TIM_CR1(TIM2_BASE) = (1U << 7);                        // ARPE
    TIM_EGR(TIM2_BASE) = 1U;
    TIM_CR1(TIM2_BASE) |= 1U;

    trt_runtime_set_mode_command(command);

    // Restore the saved state only on matching hardware; otherwise drop it (see PERSISTENCE).
    if (trt_runtime_hwid() == MODE_ID)
    {
        active = 1U;
        apply(load());
    }
    else
    {
        clear_saved();
        apply(0U);
    }
}

void mode_loop(void)
{
    const uint8_t match = (trt_runtime_hwid() == MODE_ID);
    if (!match && active)       // HWID changed while running: MISMATCH, discard the state
    {
        active = 0U;
        clear_saved();
        apply(0U);
    }
    else if (match && !active)
    {
        active = 1U;
    }

    if (reboot_pending && (int32_t)(mode_time_us() - reboot_at_us) >= 0)
        SCB_AIRCR = 0x05FA0004UL;  // SYSRESETREQ
}

#endif /* MODE_0013_LEDCTL */
