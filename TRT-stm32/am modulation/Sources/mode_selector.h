#pragma once

// TRT standard modes and selection of the one compiled into this image.
//
// A firmware image is TRT-Core + Base Mode + at most one mode. The mode ID equals the HWID family
// code of the daughter board it drives (TRT_CHAINING_SPEC_v0.1, decision D-09) and is the same on
// every TRT platform (STM32, Arduino, ESP32); see docs/modes.md. Each mode is
// modes/mode_<ID>_<name>.c, guarded by `#if ACTIVE_MODE == MODE_<ID>_<NAME>`, so exactly one is
// compiled. Select it by editing ACTIVE_MODE, or from the build with -DACTIVE_MODE=MODE_<ID>_<NAME>
// (what `trt build stm32 mode_<id>_<name>` and `trt board update` do).
//
// Mode 0000 (Base Mode) is not a normal mode: it is the recovery / maintenance runtime (TRT-Core,
// discovery, information, HWID, update, heartbeat). It is present in every image; MODE_0000_BASE
// builds an image that runs Base Mode alone.
//
// HWID codes without a mode: 0001 self-describing module (read its descriptor), 0014 factory test fixture,
// 0015 fault / invalid (all lines high). Codes 0008-0011 are reserved families in D-09, used today by the modes below.

#define MODE_0000_BASE         0   // HWID 0000  Base Mode: no daughter board, recovery / maintenance
#define MODE_0002_ANALOG       2   // HWID 0010  Analog family: DAC1 / PA4 pulse train
#define MODE_0003_KEYPAD       3   // HWID 0011  Keypad (switch matrix) family (placeholder)
#define MODE_0004_ENCODER      4   // HWID 0100  Encoder family (placeholder)
#define MODE_0005_DISPLAY_I2C  5   // HWID 0101  I2C display, OLED (placeholder)
#define MODE_0006_DISPLAY_SPI  6   // HWID 0110  SPI display, TFT (placeholder)
#define MODE_0007_LED          7   // HWID 0111  Addressable LED, rings and strips (placeholder)
#define MODE_0008_ANALOG_READ  8   // HWID 1000  A0 (PA0) reading for `trt board read <address> A0` (family 8, reserved in D-09)
// Experimental modes on reserved HWID codes 9-11 (NUCLEO-L476RG only; IDs provisional, may be renumbered).
#define MODE_0009_NEOPIXEL     9   // HWID 1001  NeoPixel (WS2812) matrix controller
#define MODE_0010_DIGITALREAD  10  // HWID 1010  Digital signal reader (button-triggered capture)
#define MODE_0011_PWMGEN       11  // HWID 1011  PWM generator controlled by a potentiometer
#define MODE_0012_BLINK        12  // HWID 1100  Blink / test (experimental range: never in production)
#define MODE_0013_LEDCTL       13  // HWID 1101  LED control by TRT command, state kept across resets (L476RG only)
// IDs outside the HWID range (0..15): never selected by a HWID, built and flashed by name only.
#define MODE_0016_SIGGEN       16  // no HWID  Signal generator: DAC + encoder (experimental, L476RG only; was 0008)

#ifndef ACTIVE_MODE
#define ACTIVE_MODE MODE_0012_BLINK
#endif
