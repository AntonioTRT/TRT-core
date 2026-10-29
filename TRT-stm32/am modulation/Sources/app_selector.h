#pragma once

// Application registry and selection.
//
// Each application owns one ID below and one file programs/program_<name>.c
// guarded by `#if ACTIVE_PROGRAM == PROGRAM_<NAME>`. Exactly one is compiled in.
//
// Select the application by editing ACTIVE_PROGRAM, or from the build with
// -DACTIVE_PROGRAM=PROGRAM_<NAME> (what `trt flash stm32 program_<name>` does).

#define PROGRAM_IDLE         0
#define PROGRAM_BLINK        1
#define PROGRAM_PULSE_TRAIN  2

#ifndef ACTIVE_PROGRAM
#define ACTIVE_PROGRAM PROGRAM_BLINK
#endif
