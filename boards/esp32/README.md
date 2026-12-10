# ESP32 Board Family Integration

> Status: **ACTIVE (partial)** - existing discovery-only runtime (address 301). Mode architecture, HWID, `trt board update`, I2C chaining and peripheral support are **PLANNED** (ESP32 integration pending); see [../../docs/platform-status.md](../../docs/platform-status.md).


This directory is the integration boundary for ESP32 board variants that run TRT-core.

Integration responsibilities:

1. Implement board interfaces consumed by TRT-core.
2. Provide one or more ITransport adapters.
3. Register capabilities and modules at startup.
4. Bind configuration defaults and persistent storage.
5. Run the non-blocking main loop defined by TRT-core execution model.

TRT-core architecture remains unchanged; only ESP32 adapters and board-specific wiring live here.


## Runtime (discovery only)

`runtime/` mirrors `boards/arduino/runtime/` and `boards/stm32/runtime/` and consumes the shared `trt-core/` sources unchanged:

| File | Role |
|---|---|
| `esp32_board_profile.h` | Static identity: board address 301, type `ESP32`, name `Generic ESP32`, revision `1.0`, firmware `0.1.0`, 115200 baud |
| `esp32_serial_transport.*` | `ITransport` over the Arduino-core `HardwareSerial` (`Serial`, UART0) |
| `esp32_frame_runtime.*` | Byte-to-frame assembly, `CommandDispatcher` dispatch and response encoding |
| `trt_runtime.*` | Composes `BoardContext`, registers the `SYSTEM` capability and `SystemService`, exposes `trt_runtime_setup()` / `trt_runtime_poll()` |

Supported commands: `PING`, `INFO`, `STATUS`, `FW_VERSION`, `BOARD_VERSION`, `CAPABILITIES`, `BUILD_ID` (all provided by the shared `SystemService`), plus the `HEARTBEAT` event. GPIO, ADC, DAC, PWM, SPI, I2C, LCD, LED ring and modules are not implemented; `trt_runtime.cpp` marks where they will be registered.

Build with `tools/upload.py`: set `BOARD = "esp32dev"` (any `esp32*` PlatformIO board), `BOARD_ID = 301`, `PROJECT = "esp32_discovery"`, `TRT_HAS_STL = 1`, `TRT_HAS_DYNAMIC_MEMORY = 1`, `TRT_HAS_MODULES = 1`, `TRT_MAX_FRAME_SIZE = 256`. The uploader then stages this runtime instead of the Arduino one. The build ID reported by `BUILD_ID` is the constant in `esp32_board_profile.h` (the generated `trt_board_profile.h` is not used by this runtime).

Validate with `trt discover`, then `trt board info 301` (note: `board info` currently opens COM4).
