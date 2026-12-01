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

The other values a host may want are already served by the V0.1 commands: firmware version (FW_VERSION), hardware revision (BOARD_VERSION), build identifier (BUILD_ID), capabilities (CAPABILITIES), status (STATUS), and the INFO fields (board name, revision, firmware, protocol, serial placeholder, board family). Board ID is in every frame header. The transport is known to the host and is not a firmware query. Build date and build time are not available in TRT-Core and are not reported.

## Chain Management (Phase 1)

Range 0x0020-0x003F is reserved for chain and module management (TRT_CHAINING_SPEC_v0.1, section 18). Phase 1 uses two identifiers; see `chaining.md`. Runtimes without an I2C link answer NACK ERROR_UNSUPPORTED_COMMAND.

| ID (hex) | Name | Direction | Payload / reply |
|---|---|---|---|
| 0x0020 | CHAIN_ASSIGN_ID | Master -> Slave (I2C link) | Request: 2 bytes, big-endian chained TRT address x02..x09 (e.g. 202; `addressing.md`). The slave answers with it as BOARD_ID from then on. ACK when taken; NACK ERROR_INVALID_ARGUMENT for any other address or when the receiver has a host session |
| 0x0021 | CHAIN_TOPOLOGY | Host -> Board | DATA, read-only: role (1 byte: 0 STANDALONE, 1 MASTER, 2 SLAVE), transport (1 byte: 0 UART, 1 I2C), TRT address (2), parent address (2, 0 = none), then per occupied downstream port: port (1), assigned TRT address (2), the board's previous address (2) |

BOARD_ID 0xFFFF (reserved for broadcast) addresses "whichever board is on this link": the master's discovery PING uses it before the slave has an address. It never appears at the CLI.

## Response and Event Identifiers

| ID (hex) | Name | Direction | Notes |
|---|---|---|---|
| 0x8001 | ACK | Board -> Host | Response |
| 0x8002 | NACK | Board -> Host | Response |
| 0x8003 | DATA | Board -> Host | Response |
| 0x9001 | HEARTBEAT | Board -> Host | Event, sent with FLAGS `0x02`; not a reply to any request. See `event-system.md`. |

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
