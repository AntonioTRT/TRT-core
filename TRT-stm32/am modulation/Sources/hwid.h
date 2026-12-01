#pragma once

#include <stdint.h>

// Hardware ID (HWID) of the attached daughter board, read from the Arduino-header ID pins:
//
//   bit 0 = D3 (PB3), bit 1 = D4 (PB5), bit 2 = D5 (PB4), bit 3 = D6 (PB10)
//
// A pin tied to VCC reads 1, a pin tied to GND or left open reads 0 (internal pull-down),
// so a carrier board with no daughter board fitted reads HWID 0.
// Example: D3=GND, D4=VCC, D5=GND, D6=GND -> 0b0010 -> HWID 0010 -> mode_0002_analog. Codes: TRT_CHAINING_SPEC_v0.1 D-09.
//
// Call once at boot, before the mode configures any pins. The ID pins are left as inputs
// with pull-down.

#ifdef __cplusplus
extern "C" {
#endif

uint16_t hwid_read(void);

// One raw sample of the ID lines (no reconfiguration, no waiting). Valid after hwid_read();
// TRT-Core calls it periodically to notice a daughter-board change while running.
uint16_t hwid_sample(void);

#ifdef __cplusplus
}
#endif
