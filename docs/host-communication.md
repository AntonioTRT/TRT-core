# Host Communication Model

## Purpose

This document defines the strict separation between host-issued commands and board-generated events.

## Directional Model

### Commands

- Direction: Host -> Board
- Purpose: request state/action intent
- V0.1 mandatory commands: PING, BOARD_VERSION, FW_VERSION, INFO, STATUS, CAPABILITIES

### Events

- Direction: Board -> Host
- Purpose: report observed runtime facts and transitions
- Examples: ENCODER_ROTATED, BUTTON_CLICKED, TEMPERATURE_WARNING
- Implemented today: HEARTBEAT (FLAGS `0x02`, COMMAND `0x9001`, about once per second). It is a runtime presence indicator and does not replace discovery. See `event-system.md`.
- Chaining (STM32): CHAIN_LINK (`0x9004`) diagnostics events, and a chain master's heartbeats in its chained board's name (BEAT). Host frames addressed to a chained board (e.g. 202) are forwarded by the master over I2C. See `chaining.md`.

## Design Rule

Host communication is a communication layer, not an execution owner.

Board runtime remains autonomous and continues operating when host link is unavailable.

V0.1 commands are designed for discovery and observability, not hardware control.

## Command Flow

```mermaid
flowchart TD
    Host[Host] --> Transport[Transport]
    Transport --> Parser[Parser]
    Parser --> RxQueue[RX Queue]
    RxQueue --> CmdQueue[Command Queue]
    CmdQueue --> Dispatcher[Dispatcher]
    Dispatcher --> StateMachine[State Machine]
    StateMachine --> Service[Service]
    Service --> Response[Response]
    Response --> TxQueue[TX Queue]
    TxQueue --> Transport
```

Commands must not directly manipulate hardware behavior. State machine policy determines resulting outputs.

## Event Flow

```mermaid
flowchart TD
    Source[Service or Module] --> EventQueue[Event Queue]
    EventQueue --> TxQueue[TX Queue]
    TxQueue --> Transport[Transport]
    Transport --> Host[Host]
```

## Capability-Driven Responses

Boards declare capabilities at startup. Generic commands are evaluated against declared capabilities.

If a capability is unavailable, runtime returns ERROR_UNSUPPORTED_COMMAND.

The CLI should not apply board-specific command filtering logic.

## V0.1 Compatibility Baseline

All TRT-compatible boards must implement these commands:

1. PING
2. BOARD_VERSION
3. FW_VERSION
4. INFO
5. STATUS
6. CAPABILITIES

If any command in this set is not supported, the board is not TRT-compatible for V0.1.

