#include <stddef.h>

#include "app.h"
#include "app_config.h"
#include "app_registry.h"
#include "app_select.h"
#include "hwid.h"
#include "trt_runtime.h"

// Registry-based startup, shared by every application:
//
//   TRT-Core up -> read daughter HWID -> pick application -> app->init() -> app->loop() forever
//
// TRT-Core is started and polled here, never by the application.

static app_selection_t selection;
static char reported_name[64];

static void append(size_t *length, const char *text)
{
    while (*text != '\0' && *length < sizeof(reported_name) - 1U)
    {
        reported_name[(*length)++] = *text++;
    }
    reported_name[*length] = '\0';
}

// Name for the ACTIVE_PROGRAM query: the application's name, plus ":<reason>" when selection
// fell back to idle because of an error, e.g. "app_0000_idle:hwid_fault" or
// "app_0000_idle:ambiguous_hwid_4". This is the only error channel until the board profile can
// drive an indicator or STATUS can carry it.
static void build_reported_name(void)
{
    size_t length = 0;
    reported_name[0] = '\0';
    if (selection.app != NULL)
    {
        append(&length, selection.app->name);
    }
    if (app_selection_is_error(selection.reason))
    {
        append(&length, ":");
        append(&length, app_selection_reason_text(selection.reason));
        if (selection.reason == APP_SEL_HWID_NO_APP || selection.reason == APP_SEL_HWID_AMBIGUOUS)
        {
            const char digits[] = "0123456789abcdef";
            const char hwid[2] = { digits[selection.hwid & 0x0FU], '\0' };
            append(&length, "_hwid_");
            append(&length, hwid);
        }
    }
}

static void service(void)
{
    trt_runtime_poll();
}

void app_init(void)
{
    trt_runtime_setup();
    trt_runtime_poll();  // starts the SysTick-based clock that HWID debouncing and app_time_us() use

    const int32_t override_id = APP_OVERRIDE_ID;
    const uint8_t hwid = (override_id >= 0) ? HWID_NONE : hwid_read(service);
    selection = app_select(hwid, override_id);

    build_reported_name();
    trt_runtime_set_active_program(reported_name);

    if (selection.app != NULL && selection.app->init != NULL)
    {
        selection.app->init();
    }
}

void app_loop(void)
{
    trt_runtime_poll();
    if (selection.app != NULL && selection.app->loop != NULL)
    {
        selection.app->loop();
    }
}

const app_selection_t *app_selection(void)
{
    return &selection;
}
