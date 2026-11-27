#pragma once

#include <stdint.h>

#include "app_registry.h"

// Application selection policy. Pure logic: no hardware, no TRT-Core, so it can be unit tested
// on a host.
//
//   override >= 0        -> that application (development override); HWID is ignored
//   HWID 0x0             -> app_0000_idle (nothing attached; not an error)
//   HWID 0xF             -> app_0000_idle + error (fault or invalid)
//   HWID 0x1..0xE        -> the one application whose hwid_family matches
//                           none matches  -> app_0000_idle (unknown HWID, not an error)
//                           several match -> app_0000_idle + error (needs a descriptor probe)
//   unknown override ID  -> app_0000_idle + error

typedef enum {
    APP_SEL_HWID = 0,         // exactly one application matched the HWID
    APP_SEL_OVERRIDE,         // development override
    APP_SEL_HWID_NONE,        // HWID 0x0, idle
    APP_SEL_HWID_FAULT,       // HWID 0xF, idle + error
    APP_SEL_HWID_NO_APP,      // valid HWID, no application registered for it, idle (not an error)
    APP_SEL_HWID_AMBIGUOUS,   // valid HWID, several applications registered for it, idle + error
    APP_SEL_OVERRIDE_UNKNOWN, // override ID is not registered, idle + error
    APP_SEL_NO_IDLE           // registry has no app_0000: app is NULL (CMake normally prevents this)
} app_select_reason_t;

typedef struct {
    const trt_app_t *app;       // what to run; NULL only for APP_SEL_NO_IDLE
    app_select_reason_t reason;
    uint8_t hwid;               // the HWID that was used; meaningless for override reasons
} app_selection_t;

#ifdef __cplusplus
extern "C" {
#endif

// override_id < 0 means "no override".
app_selection_t app_select(uint8_t hwid, int32_t override_id);

// Non-zero when the selection fell back to idle because something is wrong.
int app_selection_is_error(app_select_reason_t reason);

// Short token for the error reasons ("hwid_fault", "no_app", ...); "" for the normal ones.
const char *app_selection_reason_text(app_select_reason_t reason);

#ifdef __cplusplus
}
#endif
