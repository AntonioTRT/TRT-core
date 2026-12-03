# Board chaining

> Status: Phase 1 (roles, addresses, discovery/assignment) and a one-hop subset of Phase 2 (host commands to a
> chained board, the chained board's BEAT, link diagnostics) run on STM32 (NUCLEO-L073RZ and NUCLEO-L476RG,
> either one as master or slave). Arduino Uno: slave side only. Design source:
> `trt_docs/TRT-Docs/08_Deliverables/TRT_CHAINING_SPEC_v0.1.md` (D-01 roles, D-03 point-to-point segments, D-07 link
> address 0x10, section 14.1 link registers). Addressing deliberately differs from D-08 (path IDs): see
> `addressing.md`.

Goal: a board connected to another TRT board by a 4-wire connection (VCC, GND, SDA, SCL) becomes a TRT node
by itself, reachable from the PC through the board that is on USB.

Not implemented: events from the slave other than its BEAT, firmware update over the chain, CRC, multi-hop,
more than one I2C port per master.

## Quick start (two NUCLEO boards)

1. Flash both boards with the same Base Mode, **one board plugged in at a time** (`trt flash stm32`; with two
   ST-LINKs connected the CLI cannot tell which one to program).
2. Wire D14 ↔ D14 (SDA), D15 ↔ D15 (SCL), GND ↔ GND. Keep only the master on USB; power the other board
   separately (or from the master, spec section 8).
3. `trt listen` (or `trt boards`). The CLI's first frame makes the USB board the master; within about 30 ms it
   finds the other board and gives it address 202.
4. `trt boards` lists `201 COM9` and `202 I2C`; `trt board info 202`, `trt board hwid 202`, ... work through
   201; `trt listen` shows 202 with Transport `I2C 0x10` and message `BEAT`; `trt listen-verbose` shows every frame
   on the I2C link.

## What runs

```text
USB ── Board 201 (MASTER) ──I2C port 1── Board 202 (SLAVE; was 201 before assignment)

master (host session)                     slave (STANDALONE, I2C target at 0x10)
PING, BOARD_ID 0xFFFF   ── TX_FRAME ──>   dispatched by the normal dispatcher
                        <── RX_FRAME ──   ACK (header BOARD_ID = its own address, e.g. 201)
CHAIN_ASSIGN_ID 202     ── TX_FRAME ──>   role SLAVE, address 202 (RAM only)
                        <── RX_FRAME ──   ACK, BOARD_ID 202 from now on
every 1 s: HWID query to 202 (presence check; each answer = 202's BEAT to the host)
host frame for 202      ── TX_FRAME ──>   dispatched; reply with the same SEQ_ID
                        <── RX_FRAME ──   reply, sent to the host unchanged
```

Only TRT V0.1 frames and the existing dispatcher are used: the link carries the same frames as the USB serial
port, and the slave answers them with the same handlers.

## Roles (`RuntimeRole`, see `addressing.md`)

| Role | When |
|---|---|
| STANDALONE | At boot, and whenever nothing is chained. Without a host session the board also listens as I2C target at 0x10 (non-blocking: USB serial, heartbeat, HWID monitor and mode keep running). |
| MASTER | Host session (first valid TRT frame on the USB serial port) **and** a board assigned below it. On the host session the I2C target is switched off and discovery runs every second; the role is MASTER as soon as a board is assigned and back to STANDALONE when the last one is lost. |
| SLAVE | CHAIN_ASSIGN_ID received over I2C. The assigned address is kept in RAM until reset. |

**Why a host frame, not USB power:** neither the NUCLEO nor the Uno has a signal for "USB connected". The ST-LINK /
USB-serial bridge is powered on both boards in a chain, so a power-based test would make both masters. A host that
talks to the board is the reliable criterion available on every platform today. A platform with real USB
detection (e.g. ESP32-S3 native USB) can call `note_host_session()` at boot.

Consequences:

- A board starts discovering only after the PC talked to it. `trt listen` / `trt listen-verbose` send one PING
  (BOARD_ID 2, SEQ 0xFFFF; reply hidden) when they open a port and again when the board restarts (heartbeat with
  SEQ 1), so the master starts by itself. `trt boards`, `trt discover` and every `trt board` command do it too.
- The host session lasts until reset. A board that already has one refuses CHAIN_ASSIGN_ID.
- **Two boards on USB:** every `trt` command talks to every port, so both become masters, both stay 201 and the I2C
  bus shows only address bytes (each master's PING is not acknowledged). Keep only the master on USB. If it happens:
  reset the board that should be the slave without any `trt` command running on its port.

## Addresses

Frozen TRT address model: `addressing.md`. In short, the board on port *p* of master x01 gets x01 + *p* (201 → 202,
203). After the assignment the slave answers with that address as BOARD_ID, so routing is "frame for 202 → master
201's port 1" with no translation. The I2C link address 0x10 and the discovery broadcast 0xFFFF stay inside
TRT-Core.

**One slave per I2C port.** Every unassigned slave listens at 0x10, so two slaves on the same two wires would both
answer. Spec D-03 keeps every segment point to point. A second chained board needs a second master port (second
I2C peripheral: `add_port(2, ...)` → 203) or to hang below the first (multi-hop, a later phase).

## Commands to a chained board (one hop)

The host sends a normal frame with BOARD_ID 202 to the master's serial port. The master (`ChainMaster::forward`,
called from `Stm32FrameRuntime::process_frame` through `set_forwarder`) finds 202 in its downstream table, writes
the frame unchanged to that port's link and polls LINK_STATUS every 5 ms for the reply with the same SEQ_ID (at most
100 ms; the master's main loop waits meanwhile, its USB receive buffer keeps incoming bytes). The reply goes to the
host unchanged (BOARD_ID 202). No reply: NACK `ERROR_TIMEOUT` (0x0005) with BOARD_ID 202. Frames for any other
address (the master's own, the CLI's probe address 2, ...) are handled by the master as before. Replies longer
than the link's 128 bytes cannot pass (they end as a timeout); all query replies are far shorter.

CLI: discovery reads CHAIN_TOPOLOGY from each STM32 it finds, probes every chained board through the master and
caches 202 → the master's COM port, so `trt board info 202`, `trt board hwid 202`, ... go through the master.
`trt boards` / `trt discover` list it with Transport `I2C`. A master whose firmware does not forward answers the
probe for 202 itself; discovery then skips 202 instead of listing 201 twice. `trt flash` and `trt stm32 test`
ignore chained boards.

## Presence check and BEAT

Once 202 is assigned, the master queries its HWID (0x000B, to address 202) every second instead of the broadcast
PING:

- an answer in 202's name: 202 is present; the master sends the host a HEARTBEAT event frame in 202's name
  (BOARD_ID 202, HWID payload; SEQ restarts at 1 after each assignment). The CLI calls it **BEAT**: it proves that
  202 answers over I2C, not that 202 reported itself (202's own heartbeat goes only to its own USB port);
- an answer from another address: the slave restarted (its address is in RAM only); the master frees the port and
  assigns the address again in the same exchange;
- three missed answers: the port is freed and discovered again.

**Mode values (A0).** After each answered presence check the master also reads A0 from the slave (ANALOG_READ
`0x000C`, input 0) and sends the host a MODE_VALUE event (`0x9005`) in the slave's name with the raw value, so
`trt listen` shows `BEAT  A0=3409` for 202 just as `HEARTBEAT  A0=3409` for a board on its own port. A slave whose
mode publishes no analog input answers NACK and is not asked again until it is assigned again. A failed read never
counts as a missed presence check. One extra I2C exchange per second; only A0 for now.

`trt listen` shows the master and its chained board:

```text
│ Board │ Transport │ HWID │ Message   │
│ 201   │ COM9      │ 0000 │ HEARTBEAT │
│ 202   │ I2C 0x10  │ 0000 │ BEAT      │
```

The beat is bright red for a moment on every (heart)beat, then dark red, dark grey after about two missed beats
(2.5 s), and the row leaves the table after 5 s. `POWER-ON` after the beat in Message marks the first beat after a
(re)assignment.

## Watching the link: `trt listen-verbose`

With `kChainLinkEvents` (`stm32_board_profile.h`, on by default) both boards report every frame on the I2C link to
the host as event CHAIN_LINK (0x9004; 0x9002/0x9003 are reserved by the spec). Payload (8 bytes): side (master /
slave), direction (sent / received), status (ok, no ACK, no reply, damaged frame), port, BOARD_ID and COMMAND of the
frame. Only the header is reported. `trt listen-verbose` prints every frame as one line:

```text
 time [s]  port   board  seq    frame
    0.002  COM10   ---    port opened
    0.011  COM10    201  #1     I2C master port 1 sent PING board broadcast: ok
    0.021  COM10    201  #2     I2C master port 1 received ACK board 202: ok
    0.026  COM10    201  #3     I2C master port 1 sent CHAIN_ASSIGN_ID board broadcast: ok
    0.036  COM10    201  #4     I2C master port 1 received ACK board 202: ok
    1.102  COM10    201  #25    I2C master port 1 sent HWID board 202: ok
    1.112  COM10    201  #26    I2C master port 1 received DATA board 202: ok
    1.117  COM10    202  #3     BEAT HWID=0000
```

Reading it:

| Line on the master | Meaning |
|---|---|
| `sent PING board broadcast: NO ACK (nothing answers I2C address 0x10)` | No slave listening: wiring, the other board is not running TRT, or it is a master too. On an oscilloscope: the address byte only. |
| `received ...: NO REPLY (timeout)` | The slave took the frame but did not answer within 100 ms. |
| `sent HWID board 202` / `received DATA board 202` once a second | Chain up; each pair is one BEAT. |
| `received ACK board 201` after `sent ... board 202` | The slave restarted; the master assigns 202 again. |

A slave without USB is only seen through the master's lines. Each board sends at most about two 22-byte
CHAIN_LINK events per second.

## Code

| Piece | File |
|---|---|
| Roles, node address, downstream table | `trt-core/core/board/chain_state.h` (header-only, every runtime) |
| CHAIN_ASSIGN_ID / CHAIN_TOPOLOGY handlers (also non-STL runtimes) | `trt-core/core/chain/chain_commands.*` |
| Link controller side, discovery/assignment, presence check + BEAT, forwarding | `trt-core/core/chain/chain_service.*` (STL runtimes) |
| CHAIN_LINK event payload | `trt-core/core/chain/link_event.h` |
| I2C link, target side (LINK_STATUS / RX_FRAME / TX_FRAME, used as an `ITransport`) | `trt-core/transports/i2c/i2c_link.*` |
| STM32 I2C1 (PB8 SCL = D15, PB9 SDA = D14, 100 kHz; controller polled, target by interrupt) | `boards/stm32/runtime/stm32_i2c.*` |
| Link frames through the normal parse → dispatch → reply path; host session; forwarding hook; BEAT and CHAIN_LINK frames | `boards/stm32/runtime/stm32_frame_runtime.*` |
| Wiring, role switch, `kChainEnabled`, `kChainLinkEvents` | `boards/stm32/runtime/trt_runtime.cpp`, `stm32_board_profile.h` |
| Host test (master + slave through an in-memory bus) | `trt-core/tests/chain_tests.cpp` (CMake target `trt_chain_tests`) |
| CLI: chained discovery, BEAT, `listen-verbose`, port following | TRT-cli `services/board_discovery_service.py`, `services/listen_service.py`, `commands/listen.py`, `core/node.py` |

The STM32 USART2 receive path is interrupt driven (ring buffer). With polled reception, any main-loop pass longer
than one byte time (87 µs at 115200) lost a byte; one I2C frame takes about 1.5 ms. Measured on the NUCLEO-L073RZ
with the master polling: 1000/1000 replies, 4 to 6 ms each.

Arduino Uno: **slave side only** (`boards/arduino/runtime/arduino_i2c_link.*`, Wire library, SDA = A4, SCL = A5). It
listens at 0x10, accepts CHAIN_ASSIGN_ID, answers with the assigned address and reports SLAVE in CHAIN_TOPOLOGY. It
cannot master a chain and sends no CHAIN_LINK events. Link frames are limited to the Uno's 64-byte frame size (Wire
moves at most 32 bytes per transfer). Opening the Uno's serial port resets it and gives it a host session, so for
a chain the Uno must not be on a port the CLI opens. ESP32: carries `ChainState` (always STANDALONE / UART), no I2C
link.

## Wiring

| Signal | NUCLEO-L073RZ / NUCLEO-L476RG | Arduino Uno |
|---|---|---|
| SCL | D15 / PB8 | A5 |
| SDA | D14 / PB9 | A4 |
| GND | GND (common ground is required) | GND |
| VCC | Per spec section 8 (the master supplies the chain). On the bench the slave may have its own supply. | 5V pin (VIN needs 7-12 V) |

Internal pull-ups are enabled on both sides. Add external 4.7 kΩ pull-ups to 3.3 V for wires longer than a few
centimetres. PB8/PB9 are 5 V tolerant on both NUCLEO boards (the Uno pulls the lines up to 5 V).

## CHAIN_TOPOLOGY by hand

With pyserial: send `AA 55 01 00 00 C9 00 01 00 21 00 00 00 00` to the master. A reply DATA
`01 00 00 C9 00 00 01 00 CA 00 C9` means MASTER, UART, address 201, no parent, port 1 → board 202 (previously
201). TRT-CLI decodes it with `trt.core.node.decode_chain_topology`.

## Next steps

- Forward the slave's own events upstream; INT_N instead of polling.
- ERROR_DUAL_MASTER (0x0015) instead of a plain NACK; `TOPOLOGY_CHANGED` (0x9002) event.
- A board that also has a USB host session refuses an address: decide whether it should accept (would allow both
  boards on USB).
- `trt flash stm32` with two ST-LINKs: select the probe by serial number.
- Firmware update over the chain; CRC (FLAGS 0x10); multi-hop addressing (a slave that is itself a master: needs an
  extension of the x02..x09 rule).
