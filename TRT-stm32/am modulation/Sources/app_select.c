#include "app_select.h"

#include <stddef.h>

#include "hwid.h"

app_selection_t app_select(uint8_t hwid, int32_t override_id)
{
    app_selection_t selection;
    selection.app = app_find_by_id(APP_ID_IDLE);
    selection.hwid = hwid;

    if (selection.app == NULL)
    {
        selection.reason = APP_SEL_NO_IDLE;
        return selection;
    }

    if (override_id >= 0)
    {
        const trt_app_t *app = (override_id <= 0xFFFF) ? app_find_by_id((uint16_t)override_id) : NULL;
        if (app != NULL)
        {
            selection.app = app;
            selection.reason = APP_SEL_OVERRIDE;
        }
        else
        {
            selection.reason = APP_SEL_OVERRIDE_UNKNOWN;
        }
        return selection;
    }

    if (hwid == HWID_NONE)
    {
        selection.reason = APP_SEL_HWID_NONE;
    }
    else if (hwid >= HWID_FAULT)  /* 0xF, or anything above the 4-bit range */
    {
        selection.reason = APP_SEL_HWID_FAULT;
    }
    else
    {
        size_t matches = 0;
        const trt_app_t *app = app_find_by_hwid(hwid, &matches);
        if (matches == 1U)
        {
            selection.app = app;
            selection.reason = APP_SEL_HWID;
        }
        else
        {
            selection.reason = (matches == 0U) ? APP_SEL_HWID_NO_APP : APP_SEL_HWID_AMBIGUOUS;
        }
    }
    return selection;
}

int app_selection_is_error(app_select_reason_t reason)
{
    switch (reason)
    {
    case APP_SEL_HWID_FAULT:
    case APP_SEL_HWID_AMBIGUOUS:
    case APP_SEL_OVERRIDE_UNKNOWN:
    case APP_SEL_NO_IDLE:
        return 1;
    default:
        return 0;
    }
}

const char *app_selection_reason_text(app_select_reason_t reason)
{
    switch (reason)
    {
    case APP_SEL_HWID_FAULT:       return "hwid_fault";
    case APP_SEL_HWID_NO_APP:      return "no_app";
    case APP_SEL_HWID_AMBIGUOUS:   return "ambiguous";
    case APP_SEL_OVERRIDE_UNKNOWN: return "unknown_override";
    case APP_SEL_NO_IDLE:          return "no_idle";
    default:                       return "";
    }
}
