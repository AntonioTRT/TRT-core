# TRT-core Event System

## Purpose

The event system is the board-to-host and board-internal signaling mechanism that enables autonomous behavior without polling-driven control loops.

## Event Flow

```mermaid
flowchart TD
    Encoder[Encoder] --> EncoderService[Encoder Service]
    EncoderService --> EventQueue[Event Queue]
    EventQueue --> Serializer[Event Serializer]
    Serializer --> TxQueue[TX Queue]
    TxQueue --> Transport[Transport]
    Transport --> Host[Host]
```

## Event Sources

1. Human input services (encoder, button).
2. State transitions.
3. Module lifecycle changes.
4. Warning and fault monitors.
5. Internal operation milestones.

## Event Queue Behavior

1. Events are enqueued immediately when produced.
2. Event consumers process items in bounded batches.
3. Serialization to protocol packet occurs before TX queue placement.
4. Overflow strategy must prioritize runtime safety and observability.

## Heartbeat

The Runtime Heartbeat is the first event defined by the protocol. Every TRT-core implementation is expected to emit it periodically.

### Purpose

A developer can confirm, without sending any command, that:

1. The firmware is running.
2. Flashing was successful.
3. The transport is operational.
4. The TRT runtime is alive.

It is intended for development and validation, and is safe to leave enabled.

### Heartbeat does NOT replace discovery

Heartbeat indicates runtime presence and carries the board's HWID (2 bytes) on STM32 and Arduino. When
the running HWID monitor accepts a different HWID, the next heartbeat is sent at once instead of
waiting for the period, so `trt listen` shows `HWID CHANGED` within ~300 ms. It does not carry version or capability data. Discovery remains a host-initiated request/response exchange and stays responsible for:

- GET_VERSION (FW_VERSION)
- GET_ID (BOARD_VERSION)
- GET_CAPABILITIES (CAPABILITIES)
- GET_BUILD_ID (BUILD_ID)

### Frame

| Field | Value |
|---|---|
| FLAGS | `0x02` EVENT (`core::protocol::kFlagEvent`) |
| COMMAND | `0x9001` (`core::protocol::EventId::kHeartbeat`) |
| BOARD_ID | The emitting board |
| SEQ_ID | Incrementing counter assigned by the board (not echoed from a request) |
| PAYLOAD | Optional HWID as 2-byte big-endian value; otherwise empty |

Total size: 14 bytes without HWID, or 16 bytes with HWID. Event identifiers live in their own range (`0x9000` and above), separate from command IDs (`0x0001`-`0x0007`) and response IDs (`0x8001`-`0x8003`).

### Typical rate and behavior

- Period: `kHeartbeatIntervalMs` = 1000 ms, about 14 bytes per second without HWID, or 16 bytes per second with HWID.
- The first heartbeat is sent on the first runtime poll after boot, then once per period.
- Emission is non-blocking and independent of host traffic. The host does not need to be connected or to request it.
- The period is a compile-time constant. There is no enable/disable command.

### Architecture

```mermaid
flowchart LR
    Clock[Board millisecond clock] --> HB[HeartbeatService]
    Runtime[Frame runtime poll] --> HB
    HB --> Encoder[ProtocolEncoder]
    Encoder --> Transport[ITransport]
    Transport --> Host[Host]
```

- **Generation:** `core/services/heartbeat_service.h/.cpp`. It is shared by all platforms and contains no platform code.
- **Platform integration:** each board's frame runtime owns a `HeartbeatService`, gives it a millisecond clock and calls `poll(transport, board_id)` at the end of its own `poll()`. Arduino includes its sampled HWID; other platforms retain the empty payload unless they opt in.
  - Arduino and ESP32: `millis()`.
  - STM32: the free-running SysTick counter. It must be polled more often than about once per second.
- **Transport independence:** the service only writes encoded bytes through `ITransport::send()`. It does not know whether the link is serial, USB, CAN or TCP.
- **Memory:** both the STL path and the static-memory path (`TRT_HAS_STL=0`, used by Arduino Uno) are supported; the static path encodes into a fixed 16-byte stack buffer.
- **Why an event frame:** it uses the EVENT flag reserved by the wire format, so no new frame type or transport is needed and the same frame works on every platform.

### Platform status

| Platform | Heartbeat |
|---|---|
| Arduino | Yes |
| ESP32 | Yes |
| STM32 | Yes |
| Simulator | No (not emitted) |
| RP2040 | Not available yet; no runtime exists. A new runtime must follow the rule above. |

### Host side

The host handles heartbeats with `trt listen`, `trt board listen <id>` and `trt listen-verbose` (see `docs/cli-reference.md` in the TRT-CLI repository). A chain master also sends a heartbeat in its chained board's name (BOARD_ID 202) once per second while that board answers over I2C; the CLI shows it as BEAT (`chaining.md`). The chaining diagnostics event CHAIN_LINK (0x9004) and MODE_VALUE (0x9005: values a mode publishes, e.g. A0, raw, once per second; `core/services/mode_value_service.*`) are described in `command-identifiers.md`. Request/response clients skip event frames while waiting for a reply, so heartbeats do not corrupt discovery or other commands.

### Requirement for new ports

Every new board runtime must create a `HeartbeatService` with a millisecond clock and call `poll()` from its main loop (see `porting-guide.md`).

## Host Relationship

The host receives events as asynchronous updates. Host polling is not required for normal board behavior.

Events communicate what already happened on the board. They do not grant host ownership of board decisions.

## Example Event Sequence

1. User rotates encoder clockwise.
2. Encoder service emits ENCODER_CW.
3. State machine may update internal value and LED effect.
4. Event packet is queued and transmitted.
5. Host receives event and updates UI or logs.
