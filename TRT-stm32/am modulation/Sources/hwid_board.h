#pragma once

/*
 * HWID pin mapping: the only file that changes when the HWID lines move to another board.
 * hwid.c reads these definitions and knows no pins.
 *
 * Temporary prototype HWID mapping (NUCLEO-L073RZ)
 *
 * HWID[0] -> D3  -> PB3
 * HWID[1] -> D4  -> PB5
 * HWID[2] -> D5  -> PB4
 * HWID[3] -> D6  -> PB10
 *
 * The Arduino-header-to-GPIO mapping was taken from the Zephyr nucleo_l073rz
 * arduino_r3_connector.dtsi, not read from the ST user manual (UM1724, table of the Arduino
 * connectors); confirm it against UM1724 before wiring. PB3 also has a JTAG/SWO function; the
 * debug probe uses SWD only, and hwid.c switches the pin to a plain input.
 *
 * This mapping is temporary and will later move to the TRT production carrier.
 *
 * HWID_BITn_PORT is the GPIO port index (0 = A, 1 = B, 2 = C, ...); HWID_BITn_PIN is the pin
 * number on that port. The lines are plain inputs with no internal pull (the 10 kOhm pull-downs
 * are external). hwid.c assumes the STM32L0 GPIO layout (ports 0x400 apart, clock bit = port
 * index); a different family needs that part of hwid.c revisited, not only this file.
 */
#define HWID_BIT0_PORT 1   /* GPIOB */
#define HWID_BIT0_PIN  3   /* PB3  (D3)  */

#define HWID_BIT1_PORT 1   /* GPIOB */
#define HWID_BIT1_PIN  5   /* PB5  (D4)  */

#define HWID_BIT2_PORT 1   /* GPIOB */
#define HWID_BIT2_PIN  4   /* PB4  (D5)  */

#define HWID_BIT3_PORT 1   /* GPIOB */
#define HWID_BIT3_PIN  10  /* PB10 (D6)  */
