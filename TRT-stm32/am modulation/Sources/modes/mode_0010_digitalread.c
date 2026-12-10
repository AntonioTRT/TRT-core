#include "mode_selector.h"
#include <stdint.h>

#if ACTIVE_MODE == MODE_0010_DIGITALREAD
// @mode-description: Digital signal reader (experimental, NUCLEO-L476RG): a debounced pushbutton captures the state of configurable GPIO inputs and reports them as a TRT MODULE_EVENT.

// Press the button: the states of all configured inputs are sampled at that moment and sent to the host
// as one MODULE_EVENT (0x9003) frame, payload = mode ID 10, then a 16-bit big-endian bit mask
// (bit n = input n of INPUT_PINS, 1 = high). The standard heartbeat is unchanged.

// ==========================================================
// PIN CONFIGURATION  (NUCLEO-L476RG, change here)
// ==========================================================

// Pushbutton:  PC13 (B1 user button on the Nucleo, active low, external pull-up on the board)
// Inputs 0..7: PA0 (A0), PA1 (A1), PA6 (D12), PA7 (D11), PB0 (A3), PB1, PC0 (A5), PC1 (A4)
//              -> see INPUT_PINS below; edit that table to add, remove or move inputs (1..16 entries).
//
// Not usable here (TRT-Core): PA2/PA3 USART2, PB3/PB4/PB5/PB10 HWID, PB8/PB9 I2C chain, PA5 LD2.

#define PIN_BTN_PORT       2U       // 0 = A, 1 = B, 2 = C
#define PIN_BTN_NUM        13U
#define BTN_ACTIVE_LEVEL   0U       // level while pressed

// { port, pin } of every input, bit order of the reported mask.
static const uint8_t INPUT_PINS[][2] = {
    {0U, 0U}, {0U, 1U}, {0U, 6U}, {0U, 7U}, {1U, 0U}, {1U, 1U}, {2U, 0U}, {2U, 1U},
};
#define INPUT_PULL         GPIO_PULLDN  // GPIO_PULLDN, GPIO_PULLUP or GPIO_NOPULL for the inputs
#define BUTTON_DEBOUNCE_US 20000U       // level must stay unchanged this long

#include <stdint.h>
#include "mode.h"
#include "mode_time.h"
#include "mode_l476.h"

#define NUM_INPUTS (sizeof(INPUT_PINS) / sizeof(INPUT_PINS[0]))
_Static_assert(NUM_INPUTS >= 1U && NUM_INPUTS <= 16U, "1..16 inputs");

const char mode_name[] = "mode_0010_digitalread";

static uint8_t raw_level = 1U;
static uint8_t stable_level = 1U;
static uint32_t changed_us;

void mode_init(void)
{
    gpio_config(PIN_BTN_PORT, PIN_BTN_NUM, GPIO_IN, 0, BTN_ACTIVE_LEVEL ? GPIO_PULLDN : GPIO_PULLUP);
    for (uint32_t i = 0; i < NUM_INPUTS; ++i)
        gpio_config(INPUT_PINS[i][0], INPUT_PINS[i][1], GPIO_IN, 0, INPUT_PULL);
    raw_level = stable_level = (uint8_t)gpio_read(PIN_BTN_PORT, PIN_BTN_NUM);
    changed_us = mode_time_us();
}

void mode_loop(void)
{
    const uint32_t now = mode_time_us();
    const uint8_t level = (uint8_t)gpio_read(PIN_BTN_PORT, PIN_BTN_NUM);
    if (level != raw_level)
    {
        raw_level = level;
        changed_us = now;
        return;
    }
    if (level == stable_level || (uint32_t)(now - changed_us) < BUTTON_DEBOUNCE_US)
        return;
    stable_level = level;
    if (level != BTN_ACTIVE_LEVEL)
        return;  // release: nothing to do

    uint16_t mask = 0U;
    for (uint32_t i = 0; i < NUM_INPUTS; ++i)
        mask |= (uint16_t)(gpio_read(INPUT_PINS[i][0], INPUT_PINS[i][1]) << i);
    const uint8_t data[2] = {(uint8_t)(mask >> 8), (uint8_t)(mask & 0xFFU)};
    trt_runtime_send_module_event(MODE_0010_DIGITALREAD, data, sizeof(data));
}

#endif /* MODE_0010_DIGITALREAD */
