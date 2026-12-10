# TRT Protocol V0.1 Command Identifiers

## Status

This document freezes the first official TRT command identifier table for protocol V0.1.

These identifiers are mandatory and platform-independent.

## Mandatory Command Table

| ID (hex) | Name | Direction | Required |
|---|---|---|---|
| 0x0001 | PING | Host -> Board | Yes |
| 0x0002 | FW_VERSION | Host -> Board | Yes |
| 0x0003 | BOARD_VERSION | Host -> Board | Yes |
| 0x0004 | INFO | Host -> Board | Yes |
| 0x0005 | STATUS | Host -> Board | Yes |
| 0x0006 | CAPABILITIES | Host -> Board | Yes |
| 0x0007 | BUILD_ID | Host -> Board | Discovery extension |

Compatibility rule:

- Every TRT-compatible board MUST implement all identifiers above.

## Query Extension

Read-only commands appended above the V0.1 mandatory set. They report information the board already holds and control nothing. A board that cannot provide the value answers NACK with ERROR_UNSUPPORTED_COMMAND, so hosts must tolerate older firmware.

| ID (hex) | Name | Direction | Reply (DATA) |
|---|---|---|---|
| 0x0008 | UPTIME | Host -> Board | 4 bytes, big-endian milliseconds since boot (needs a clock supplied by the runtime) |
| 0x0009 | RUNTIME | Host -> Board | 1 byte runtime state: 0x01 RUNNING |
| 0x000A | ACTIVE_MODE | Host -> Board | ASCII name of the mode installed on the board, `mode_<ID>_<name>` (formerly ACTIVE_PROGRAM, same ID; unsupported if none is declared) |
| 0x000B | HWID | Host -> Board | 2 bytes, big-endian hardware ID of the daughter board, read from ID pins at boot (unsupported if the runtime reads none; see `hwid-and-firmware-update.md`) |
| 0x000C | ANALOG_READ | Host -> Board | Request: 1 byte analog input number (0 = A0, 1 = A1, ...). Reply: 2 bytes, big-endian, the latest raw reading the running mode published for that input (STM32: 12-bit, 0..4095 for 0..3.3 V; Arduino Uno: 10-bit, 0..1023). The runtime only reports the value the mode keeps; it does not touch the pin. NACK ERROR_UNSUPPORTED_COMMAND when the mode publishes no analog input; NACK ERROR_INVALID_ARGUMENT for an input the mode does not publish or a request without exactly 1 byte. A mode publishes a variable with `trt_runtime_publish_analog(input, &variable)` (STM32 and Arduino runtimes); STM32 registers the query only then. Example: STM32 `mode_0008_analog_read` (A0 = PA0) |

The other values a host may want are already served by the V0.1 commands: firmware version (FW_VERSION), hardware revision (BOARD_VERSION), build identifier (BUILD_ID), capabilities (CAPABILITIES), status (STATUS), and the INFO fields (board name, revision, firmware, protocol, serial placeholder, board family). Board ID is in every frame header. The transport is known to the host and is not a firmware query. Build date and build time are not available in TRT-Core and are not reported.

## Chain Management

Range 0x0020-0x003F is reserved for chain and module management (TRT_CHAINING_SPEC_v0.1, section 18). Two identifiers are used; see `chaining.md`. Runtimes without an I2C link answer NACK ERROR_UNSUPPORTED_COMMAND.

Commands for a chained board need no identifier of their own: the host sends the normal command with the chained address as BOARD_ID (e.g. HWID to 202) to the master's serial port; the master forwards it over I2C and returns the reply unchanged, or NACK ERROR_TIMEOUT (0x0005) with BOARD_ID 202 when the chained board does not answer within 100 ms.

| ID (hex) | Name | Direction | Payload / reply |
|---|---|---|---|
| 0x0020 | CHAIN_ASSIGN_ID | Master -> Slave (I2C link) | Request: 2 bytes, big-endian chained TRT address x02..x09 (e.g. 202; `addressing.md`). The slave answers with it as BOARD_ID from then on. ACK when taken; NACK ERROR_INVALID_ARGUMENT for any other address or when the receiver has a host session |
| 0x0021 | CHAIN_TOPOLOGY | Host -> Board | DATA, read-only: role (1 byte: 0 STANDALONE, 1 MASTER, 2 SLAVE), transport (1 byte: 0 UART, 1 I2C), TRT address (2), parent address (2, 0 = none), then per occupied downstream port: port (1), assigned TRT address (2), the board's previous address (2) |

| 0x0030 | MODE_COMMAND | Host -> Board | Mode-specific command. Payload: mode ID (1 byte), op (1), arguments. ACK, DATA or NACK from the installed mode; NACK unsupported command when the mode registered no handler or its HWID does not match. Used by `mode_0013_ledctl` (`modes.md`). STM32 only. |

BOARD_ID 0xFFFF (reserved for broadcast) addresses "whichever board is on this link": the master's discovery PING uses it before the slave has an address. It never appears at the CLI.

## Response and Event Identifiers

| ID (hex) | Name | Direction | Notes |
|---|---|---|---|
| 0x8001 | ACK | Board -> Host | Response |
| 0x8002 | NACK | Board -> Host | Response |
| 0x8003 | DATA | Board -> Host | Response |
| 0x9001 | HEARTBEAT | Board -> Host | Event, sent with FLAGS `0x02`; not a reply to any request. See `event-system.md`. A chain master also sends one in its chained board's name (BOARD_ID 202) each time that board answers its presence check: the CLI shows it as BEAT (`chaining.md`). |
| 0x9002 | TOPOLOGY_CHANGED | Board -> Host | Reserved by TRT_CHAINING_SPEC_v0.1; not sent yet. |
| 0x9003 | MODULE_EVENT | Board -> Host | Event (FLAGS `0x02`). A mode reports something: payload = mode ID (1 byte) + mode-defined data (up to 8 bytes). Sent by the experimental STM32 L476RG modes 0010 (input mask, 2 bytes) and 0011 (duty percent, 1 byte); see `modes.md`. |
| 0x9005 | MODE_VALUE | Board -> Host | Event: a value the running mode publishes, sent raw (no scaling) about once per second, one event per value, only while the mode publishes one. Payload 4 bytes: kind (0x01 analog input), input number (0 = A0), value (2, big-endian; the same number ANALOG_READ returns). `core/services/mode_value_service.*`, STM32 and Arduino. Shown in the Mode column of `trt listen`. |
| 0x9004 | CHAIN_LINK | Board -> Host | Event, chaining diagnostics: one TRT frame moved over the I2C link. Payload 8 bytes: side (0 master, 1 slave), direction (0 sent, 1 received), status (0 ok, 1 no ACK on I2C, 2 no reply in time, 3 damaged frame), port, BOARD_ID (2) and COMMAND (2) of that frame. STM32, `kChainLinkEvents`. Shown by `trt listen-verbose`. |

HEARTBEAT is a runtime presence indicator. It does not replace discovery (FW_VERSION, BOARD_VERSION, CAPABILITIES, BUILD_ID).

## Mandatory Runtime Behavior

1. Known mandatory command IDs are always recognized.
2. Command IDs without a handler return NACK with ERROR_UNSUPPORTED_COMMAND (the query extension above is optional per board).
3. Command execution must remain non-blocking and queue-based.

## Why IDs Are Frozen Now

1. CLI and simulator need deterministic binary interoperability.
2. Hardware bring-up must not block on command naming debates.
3. Trace and test tooling requires stable numeric keys.

## Expansion Strategy

Future command families may append new IDs above V0.1 range while preserving backward compatibility for 0x0001 to 0x0006.
