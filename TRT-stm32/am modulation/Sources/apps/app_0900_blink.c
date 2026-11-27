#include <stdint.h>
#include "app_registry.h"
#include "app_time.h"

/* Temporary HWID validation target.
 * Experimental HWID 0xC selects this application
 * to verify HWID detection and application selection.
 */
// Bring-up app: toggles LD2 (PA5) every 500 ms. 0x0900..0x09FF is the bring-up/test range.
// Also selectable with ACTIVE_APP_OVERRIDE=0900. Revert .hwid_family to TRT_HWID_NONE to
// remove the HWID binding.

#define RCC_IOPENR   (*(volatile uint32_t *)(0x4002102C))
#define GPIOA_MODER  (*(volatile uint32_t *)(0x50000000))
#define GPIOA_ODR    (*(volatile uint32_t *)(0x50000014))

#define BLINK_HALF_PERIOD_US 500000U

static uint32_t last_toggle_us;

static void blink_init(void)
{
    RCC_IOPENR |= (1U << 0);                                // GPIOA clock
    GPIOA_MODER = (GPIOA_MODER & ~(3U << (5 * 2))) | (1U << (5 * 2));  // PA5 (LD2) output
    last_toggle_us = app_time_us();
}

static void blink_loop(void)
{
    const uint32_t now = app_time_us();
    if ((uint32_t)(now - last_toggle_us) >= BLINK_HALF_PERIOD_US)
    {
        last_toggle_us = now;
        GPIOA_ODR ^= (1U << 5);
    }
}

const trt_app_t app_0900 = {
    .id = 0x0900,
    .name = "app_0900_blink",
    .hwid_family = 0xC,
    .init = blink_init,
    .loop = blink_loop,
};
