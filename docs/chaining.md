# Board chaining: Phase 1

> Status: Phase 1 implemented on STM32 (reference). Design source: `trt_docs/TRT-Docs/08_Deliverables/TRT_CHAINING_SPEC_v0.1.md`
> (D-01 roles, D-03 point-to-point segments, D-07 link address 0x10, section 14.1 link registers). Addressing
> deliberately differs from D-08 (path IDs): see "Addresses" below.

Goal: a board connected to another TRT board by a 4-wire connection (VCC, GND, SDA, SCL) becomes a TRT
node by itself. Phase 1 provides the roles, the node address, the I2C link and discovery/assignment.
It does **not** route host commands to slaves, forward events, update firmware over the chain, add CRC
or support multi-hop. Those are Phase 2 and later.

## What runs

```text
USB ── Board 201 (MASTER) ──I2C port 1── Board 202 (SLAVE; was 301 before assignment)

A (host session)                          B (STANDALONE, I2C target at 0x10)
PING, BOARD_ID 0xFFFF   ── TX_FRAME ──>   dispatched by the normal dispatcher
                        <── RX_FRAME ──   ACK (header BOARD_ID = 301)
CHAIN_ASSIGN_ID 202     ── TX_FRAME ──>   role SLAVE, address 202 (RAM only)
                        <── RX_FRAME ──   ACK, BOARD_ID 202 from now on (replies and heartbeat)
every 1 s: PING 202 (presence; 3 misses free the port, a re-plugged board is assigned 202 again)
```

Only TRT V0.1 frames and the existing dispatcher are used: the link carries the same frames as the
USB serial port, and the slave answers them with the same handlers.

## Roles in Phase 1 (`RuntimeRole`, see `addressing.md`)

| Role | When |
|---|---|
| STANDALONE | At boot, and whenever nothing is chained. Without a host session the board also listens as I2C target at 0x10 (non-blocking: USB serial, heartbeat, HWID monitor and mode keep running). |
| MASTER | Host session (first valid TRT frame on the USB serial port) **and** a board assigned below it. On the host session the I2C target is switched off and discovery runs every second; the role is MASTER as soon as a board is assigned and back to STANDALONE when the last one is lost. |
| SLAVE | CHAIN_ASSIGN_ID received over I2C. The assigned address is kept in RAM until reset. |

**Why a host frame, not USB power:** neither the NUCLEO nor the Uno has a signal for "USB connected". The
ST-LINK / USB-serial bridge is powered on both boards in a chain, so a power-based test would make both
masters. A host that talks to the board is the reliable criterion available on every platform today. A
platform with real USB detection (e.g. ESP32-S3 native USB) can call `note_host_session()` at boot.
Consequence: a board starts discovering after the first host command (`trt discover`, `trt boards`, ...).
The host session is kept until reset. A slave that later gets host frames answers them but stays a slave.

## Addresses

Frozen TRT address model: `addressing.md`. In short, the board on port *p* of master x01 gets x01 + *p* (201 → 202,
203). After the assignment the slave answers with that address as BOARD_ID (replies and heartbeat), so Phase 2
routing is "frame for 202 → master 201's port 1" with no translation. The I2C link address 0x10 and the discovery
broadcast 0xFFFF stay inside TRT-Core.

**One slave per I2C port.** Every unassigned slave listens at 0x10, so two slaves on the same two wires would both
answer. Spec D-03 keeps every segment point to point. In the drawing with two boards below the master, the second
board needs a second master port (second I2C peripheral: `add_port(2, ...)` → 203) or to hang below the first
(multi-hop, a later phase).

## Code

| Piece | File |
|---|---|
| Roles, node address, downstream table | `trt-core/core/board/chain_state.h` (header-only, every runtime) |
| I2C link, target side (LINK_STATUS / RX_FRAME / TX_FRAME, used as an `ITransport`) | `trt-core/transports/i2c/i2c_link.*` |
| Link controller side + master discovery/address assignment + CHAIN_ASSIGN_ID / CHAIN_TOPOLOGY handlers | `trt-core/core/chain/chain_service.*` (STL runtimes) |
| STM32 I2C1 (PB8 SCL = D15, PB9 SDA = D14, 100 kHz; controller polled, target by interrupt) | `boards/stm32/runtime/stm32_i2c.*` |
| Link frames through the normal parse → dispatch → reply path; host-session detection | `boards/stm32/runtime/stm32_frame_runtime.*` |
| Wiring, role switch, `kChainEnabled` | `boards/stm32/runtime/trt_runtime.cpp`, `stm32_board_profile.h` |
| Host test (master + slave through an in-memory bus) | `trt-core/tests/chain_tests.cpp` (CMake target `trt_chain_tests`) |

The STM32 USART2 receive path is now interrupt driven (ring buffer). With polled reception, any main-loop
pass longer than one byte time (87 µs at 115200) lost a byte. One I2C frame takes about 1.5 ms, and even
the extra clock read of the chain master made about 15 % of host requests fail. Measured on the
NUCLEO-L073RZ with the master polling: 1000/1000 replies, 4 to 6 ms each (before: 2 of 300 lost even without
chaining).

Arduino Uno: **slave side only** (`boards/arduino/runtime/arduino_i2c_link.*`, Wire library, SDA = A4, SCL = A5). It
listens at 0x10, accepts CHAIN_ASSIGN_ID, answers with the assigned address and reports SLAVE in CHAIN_TOPOLOGY. It
cannot master a chain. Link frames are limited to the Uno's 64-byte frame size (Wire itself moves at most 32 bytes per
transfer; discovery frames are 14-17 bytes). ESP32: carries `ChainState` (always STANDALONE / UART), no I2C link.

**Bench test, STM32 201 (master) + Uno (slave):** D14 ↔ A4 (SDA), D15 ↔ A5 (SCL), GND ↔ GND. Power the Uno from its
USB only if the CLI never opens its port. `trt boards` / `trt discover` open every port: that resets the Uno
(auto-reset on port open) and gives it a host session, so it then refuses to be a slave. Safer: power it from a USB
charger or from the NUCLEO's 5V pin, and query only COM9. Within ~1 s, CHAIN_TOPOLOGY on 201 reads
`01 00 00 C9 00 00 01 00 CA 00 65`: MASTER, port 1 → 202 (previously 101).

## Wiring (NUCLEO-L073RZ; Uno pins in the bench test above)

| Signal | Pin |
|---|---|
| SCL | D15 / PB8 |
| SDA | D14 / PB9 |
| GND | GND (common ground is required) |
| VCC | Per spec section 8 (the master supplies the chain); for bench tests both boards may stay on their own USB, as long as the host talks to only one of them |

Internal pull-ups are enabled on both sides. Add external 4.7 kΩ pull-ups to 3.3 V for wires longer than a
few centimetres.

## Checking it

`CHAIN_TOPOLOGY` (0x0021) has no CLI command yet. With pyserial: send
`AA 55 01 00 00 C9 00 01 00 21 00 00 00 00` to the master. A reply DATA `01 00 00 C9 00 00 01 00 CA 01 2D`
means MASTER, UART, address 201, no parent, port 1 → board 202 (previously 301). TRT-CLI decodes it with
`trt.core.node.decode_chain_topology`.

## Heartbeat and transport display (prepared, not built)

The heartbeat is unchanged (same frame, same payload; BOARD_ID is the board's TRT address). The CLI now shows a
`Transport` column (`trt boards`, `trt discover`, `trt listen`) with the serial port. For chained boards nothing
new is needed on the wire either: the master lists the addresses it assigned in CHAIN_TOPOLOGY, so the CLI can
show `I2C` (via 201) for those and the COM port for the master. `ChainState::upstream()` (`kHostSerial` / `kI2c`)
holds the same fact on the board. `HeartbeatService::poll()` already takes the transport to send on, so Phase 2
can send a slave's heartbeat into its link for the master to forward.

## Commands to a chained board (one hop, STM32 master)

The host sends a normal frame with BOARD_ID 202 to the master's serial port. The master
(`ChainMaster::forward`, called from `Stm32FrameRuntime::process_frame` through `set_forwarder`) finds 202 in
its downstream table, writes the frame unchanged to that port's link and polls LINK_STATUS every 5 ms for the
reply with the same SEQ_ID (at most 100 ms, blocking the master's loop meanwhile). The reply goes to the host
unchanged (BOARD_ID 202). No reply: NACK `ERROR_TIMEOUT` (0x0005) with BOARD_ID 202. Frames for any other
address (the master's own, the CLI's probe address 2, ...) are handled by the master as before.

CLI: discovery reads CHAIN_TOPOLOGY from each STM32 it finds, probes every chained board through the master
(`trt boards` lists 202 with Transport `I2C`) and caches 202 → the master's COM port, so `trt board info 202`,
`trt board hwid 202`, ... go through the master. `trt flash` and `trt stm32 test` ignore chained boards.

Presence check and heartbeat: once 202 is assigned, the master queries its HWID (0x000B, to address 202) every
second instead of the broadcast PING. Each answer in 202's name is sent to the host as 202's HEARTBEAT (same
event frame, BOARD_ID 202, HWID payload; SEQ restarts at 1 after each assignment, so `trt listen` shows
POWER-ON). The CLI shows it as BEAT, not HEARTBEAT (it proves the I2C link answers, not that 202 reported
itself): `trt listen` lists 202 with Transport `I2C 0x10` and message `BEAT`, bright red on each beat, then dark
red, dark grey after about two missed beats. The slave itself still sends its own heartbeat
only on its own serial port. An answer from another address means the slave restarted (its address is in RAM
only): the master frees the port and assigns the address again in the same exchange. Three missed answers
free the port.

## Watching the link: `trt listen-verbose`

With `kChainLinkEvents` (stm32_board_profile.h, on by default) both boards report every frame on the I2C link
to the host as event CHAIN_LINK (0x9004; 0x9002/0x9003 are reserved by the spec). Payload: side, direction,
status (ok, no ACK, no reply, damaged), port, BOARD_ID and COMMAND of the frame. `trt listen-verbose` prints:

```text
 time [s]  port   board  seq    frame
    0.354  COM9     201  #5     I2C master port 1 sent PING board 202: ok
    0.364  COM9     201  #6     I2C master port 1 received ACK board 202: ok
```

`NO ACK (nothing answers I2C address 0x10)` on the master means no slave is listening (wiring, or both
boards are masters). A slave without USB is only seen through the master's lines.

## Phase 2 starting points

- Forward other slave events upstream (the heartbeat is reported by the master, see above); INT_N.
- ERROR_DUAL_MASTER (0x0015) instead of a plain NACK; `TOPOLOGY_CHANGED` (0x9002) event.
- A slave that also has a USB host session refuses an address (see Roles): decide whether it should accept.
- Firmware update over the chain; CRC (FLAGS 0x10); multi-hop addressing (a slave that is itself a master: needs an extension of the x02..x09 rule).
