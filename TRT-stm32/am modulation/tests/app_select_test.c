// Host-side unit test of the registry and selection policy (no ARM toolchain, no hardware).
//
//   cc -std=c11 -Wall -Werror -I../Sources app_select_test.c ../Sources/app_registry.c \
//      ../Sources/app_select.c -o app_select_test && ./app_select_test
//
// It supplies its own app_registry[] in place of the one CMake generates.

#include <stdio.h>
#include <string.h>

#include "app_select.h"
#include "hwid.h"

static void nop(void) {}

#define APP(var, ident, text, family) \
    static const trt_app_t var = { .id = ident, .name = text, .hwid_family = family, .init = nop, .loop = nop }

APP(idle,     0x0000, "app_0000_idle",              TRT_HWID_NONE);
APP(siggen,   0x0001, "app_0001_signal_generator",  TRT_HWID_NONE);
APP(pots,     0x0002, "app_0002_potentiometer",     0x2);
APP(keypad,   0x0003, "app_0003_keypad",            0x3);
APP(encoder_a, 0x0004, "app_0004_encoder_a",        0x4);
APP(encoder_b, 0x0005, "app_0005_encoder_b",        0x4);
APP(blink,    0x0900, "app_0900_blink",             0xC);  /* experimental HWID, bring-up target */

const trt_app_t *const app_registry[] = { &idle, &siggen, &pots, &keypad, &encoder_a, &encoder_b, &blink };
const size_t app_registry_count = sizeof(app_registry) / sizeof(app_registry[0]);

static int failures;

static void check(int condition, const char *what)
{
    if (!condition)
    {
        printf("FAIL: %s\n", what);
        ++failures;
    }
}

static void expect(const char *what, app_selection_t s, const trt_app_t *app, app_select_reason_t reason, int error)
{
    int ok = s.app == app && s.reason == reason && app_selection_is_error(s.reason) == error;
    if (!ok)
    {
        printf("FAIL: %s (app=%s reason=%d)\n", what, s.app ? s.app->name : "NULL", (int)s.reason);
        ++failures;
    }
}

int main(void)
{
    expect("HWID 0x0 -> idle, no error",  app_select(0x0, -1), &idle,   APP_SEL_HWID_NONE,  0);
    expect("HWID 0xF -> idle + error",    app_select(0xF, -1), &idle,   APP_SEL_HWID_FAULT, 1);
    expect("HWID above 4 bits -> fault",  app_select(0x1F, -1), &idle,  APP_SEL_HWID_FAULT, 1);
    expect("HWID 0x2 -> pots",            app_select(0x2, -1), &pots,   APP_SEL_HWID,       0);
    expect("HWID 0x3 -> keypad",          app_select(0x3, -1), &keypad, APP_SEL_HWID,       0);
    expect("HWID 0x4 -> ambiguous",       app_select(0x4, -1), &idle,   APP_SEL_HWID_AMBIGUOUS, 1);
    expect("HWID 0x5 -> no app, idle, no error", app_select(0x5, -1), &idle, APP_SEL_HWID_NO_APP, 0);
    expect("HWID 0xE -> idle, no error", app_select(0xE, -1), &idle, APP_SEL_HWID_NO_APP, 0);
    expect("HWID 0x1 -> no app, idle, no error", app_select(0x1, -1), &idle, APP_SEL_HWID_NO_APP, 0);
    expect("HWID 0xC (experimental) -> blink", app_select(0xC, -1), &blink, APP_SEL_HWID, 0);
    expect("HWID 0xD -> no app, idle, no error", app_select(0xD, -1), &idle, APP_SEL_HWID_NO_APP, 0);

    // The override wins over any HWID, including a fault, and is not an error.
    expect("override 0x0003 beats HWID 0xF", app_select(0xF, 0x0003), &keypad, APP_SEL_OVERRIDE, 0);
    expect("override 0x0003 beats HWID 0x2", app_select(0x2, 0x0003), &keypad, APP_SEL_OVERRIDE, 0);
    expect("override reaches non-HWID app",  app_select(0x0, 0x0900), &blink,  APP_SEL_OVERRIDE, 0);
    expect("override 0x0000 is valid",       app_select(0x2, 0x0000), &idle,   APP_SEL_OVERRIDE, 0);
    expect("unknown override -> idle + error", app_select(0x2, 0x0777), &idle, APP_SEL_OVERRIDE_UNKNOWN, 1);
    expect("override beyond 16 bits -> error", app_select(0x2, 0x10003), &idle, APP_SEL_OVERRIDE_UNKNOWN, 1);

    // Registry invariants (CMake enforces the first two at configure time as well).
    for (size_t i = 0; i < app_registry_count; ++i)
    {
        for (size_t j = i + 1; j < app_registry_count; ++j)
        {
            check(app_registry[i]->id != app_registry[j]->id, "IDs are unique");
        }
        check(app_registry[i]->hwid_family != 0x0 && app_registry[i]->hwid_family != 0xF,
              "no application claims HWID 0x0 or 0xF");
    }
    check(app_find_by_id(APP_ID_IDLE) == &idle, "idle is registered");
    check(strcmp(app_selection_reason_text(APP_SEL_HWID_FAULT), "hwid_fault") == 0, "reason text");

    if (failures == 0)
    {
        printf("app_select_test: all checks passed\n");
    }
    return failures == 0 ? 0 : 1;
}
