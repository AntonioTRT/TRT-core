# Arduino Board Family Integration

This directory is the integration boundary for Arduino-compatible targets that run TRT-core.
The Uno integration uses the same protocol, dispatcher, `BoardContext`, `SystemService`, and
`HeartbeatService` as the other platforms, with the existing no-STL/static-memory configuration.

## Build and upload

From the TRT-core repository (PlatformIO Core must be installed in the same Python environment;
`truststore` is optional except on networks requiring its certificate integration):

```powershell
trt list-modes arduino
trt build arduino mode_0000_base
trt flash arduino uno
```

`trt flash arduino <board> [mode]` uploads the previously built mode through the existing
`tools/upload.py` staging workflow. The default mode is `mode_0000_base`; build it first. The
generated project is kept under `.trt-build/<mode>/`; source sketches remain under
`TRT-arduino/modes/`.

The runtime owns `Serial`, responds to the shared discovery/system commands, reports ACTIVE_MODE
and HWID when the pins are stable, and emits the shared heartbeat. The current mode is a standard
`mode_<ID>_<name>` Arduino sketch; the wrapper preserves Arduino `setup()` / `loop()` and polls TRT
after each mode loop.

## Uno constraints

- The HWID bits use D3, D4, D5, D6 in bit-0-first order. Provide external pull-downs so an open/GND
  input reads zero and VCC reads one; the Uno has no internal pull-down. Runtime accepts three
  identical samples within five reads (10 ms apart); otherwise the HWID query remains unsupported.
- The runtime processes serial frames synchronously during `loop()` and runs one sketch loop between
  polls. Mode code must return promptly and must not write diagnostics to the TRT-owned `Serial`.
- Only `SYSTEM` is advertised. Peripheral capabilities and an Arduino `trt board update` workflow
  are not implemented yet; use `trt flash arduino <board> <mode>` to install a selected mode.
- Source integration is not a hardware validation claim; compile and verify on the specific Arduino
  board before relying on its pin wiring or serial upload behavior.

TRT-core architecture remains unchanged; only Arduino adapters and board-specific wiring live here.
