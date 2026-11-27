#pragma once

#include <stdint.h>

// Daughter-board HWID: 4-bit family code (TRT_CHAINING_SPEC_v0.1 section 9).
#define HWID_NONE  0x0u   // no module attached
#define HWID_FAULT 0xFu   // fault or invalid (all lines high)

#ifdef __cplusplus
extern "C" {
#endif

// One raw sample of the four HWID lines, bits 3..0 = HWID_3..HWID_0.
//
// Implemented in hwid.c, which owns the GPIO setup (lazy, inputs only, no internal pull). The
// port/pin of each bit comes from hwid_board.h (temporary NUCLEO-L073RZ prototype mapping,
// documented there); hwid.c knows no pins. Returns 0x0..0xF.
// A build with -DTRT_HWID_DEFAULT=0x.. skips the pins and returns that value (simulation).
uint8_t hwid_read_raw(void);

// Debounced HWID, as the chaining spec requires: accepted after 5 identical reads 10 ms apart.
// If the lines are still changing after 1 s, returns HWID_FAULT. `service` (optional) is called
// while waiting so the caller can keep polling TRT-Core; app_time_us() must be usable
// (the TRT runtime must already have been polled once).
uint8_t hwid_read(void (*service)(void));

#ifdef __cplusplus
}
#endif
