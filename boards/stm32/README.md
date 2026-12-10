# STM32 Board Family Integration

> Status: **ACTIVE** - STM32 runtime adapters in `runtime/`; build and flash: [../../docs/stm32-modes.md](../../docs/stm32-modes.md).


This directory is the integration boundary for STM32 board variants that run TRT-core.

Integration responsibilities:

1. Implement board interfaces consumed by TRT-core.
2. Provide one or more ITransport adapters.
3. Register capabilities and modules at startup.
4. Bind configuration defaults and persistent storage.
5. Run the non-blocking main loop defined by TRT-core execution model.

TRT-core architecture remains unchanged; only STM32 adapters and board-specific wiring live here.

`runtime/` is the adapter used by the STM32CubeIDE project `TRT-stm32/am modulation`: it receives the
HWID (`trt_runtime_set_hwid`) and the installed mode name (`trt_runtime_set_active_mode`) from the mode
launcher and registers the HWID query. Modes and the update workflow: `docs/modes.md`, `docs/stm32-modes.md`.

