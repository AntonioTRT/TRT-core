# TRT Core Upload Workflow

> Status: **ACTIVE / LEGACY** - `upload.py` builds and uploads Arduino and ESP32 projects (the `mode_<ID>_<name>` path is current; the sketch upload without `--mode` is legacy). STM32 uses the CLI / CMake / STM32CubeIDE flow ([../docs/stm32-modes.md](../docs/stm32-modes.md)).


For the legacy sketch upload, configure the constants at the top of `upload.py`, then run:

```powershell
python tools/upload.py
```

Arduino modes use the standard `mode_<ID>_<name>` naming and the shared Arduino runtime. The
initial mode is `TRT-arduino/modes/mode_0000_base.ino`; use the CLI workflow documented in
`boards/arduino/README.md` to build or upload it. Arduino `trt board update` is not implemented.

The tool leaves each source sketch under `TRT-arduino/` untouched. It stages an isolated PlatformIO project in `.trt-build/<project>/`, generates `trt-board.json`, `src/trt_board_profile.h`, and a wrapper, then invokes PlatformIO upload.

With `--mode mode_<ID>_<name>`, `upload.py` stages that mode sketch and sets ACTIVE_MODE to the
standard mode name. Add `--build-only` to compile without uploading; `--upload-existing` uploads the
previously staged mode project; `--board` selects a PlatformIO board ID and `--port` optionally
selects an upload port. Without `--mode`, the existing configured legacy sketch upload remains
unchanged.

`BOARD` is passed directly to the generated `.trt-build/<project>/platformio_wrapper.py` launcher, which runs `platformio project init --board`. The launcher injects the operating system trust store with `truststore` before importing PlatformIO, allowing PlatformIO downloads to use corporate SSL-inspection certificates. PlatformIO resolves the platform, toolchain, and board definition, so the upload tool does not maintain a board allowlist. Invalid board IDs are reported by PlatformIO.

The generated project uses the Arduino framework because it wraps an Arduino `.ino` application. It can target Arduino-framework PlatformIO boards, including AVR, ESP32, and STM32 Arduino targets. A non-Arduino framework requires a different wrapper and runtime adapter.

The serial redirect is optional. Set `REDIRECT_APPLICATION_SERIAL_TO_SERIAL1` to `True` only for boards and applications where `Serial1` exists and application logs must be separate from the TRT transport. The upload tool does not validate this; the adapter/runtime owns serial capability decisions.

A `build_registry.csv` row is appended only after PlatformIO reports that both compilation and upload succeeded. Failed attempts reuse the next unconsumed build ID.

For an Uno the generated project uses `TRT_HAS_STL=0`, fixed frame and payload buffers, a static
command table, a capability bitset, and static board/runtime objects. The runtime owns the primary
`Serial` transport, registers the shared system commands plus HWID, and reports the mode profile
and stable pin-read HWID. `SystemService` and `HeartbeatService` remain shared TRT-Core services.

The generated wrapper preserves the application lifecycle by renaming its `setup()` and `loop()`:

```cpp
void setup() {
	trt_runtime_setup();
	trt_application_setup();
}

void loop() {
	trt_application_loop();
	trt_runtime_poll();
}
```

TRT runtime setup runs before application setup. The wrapper runs the application loop and then
polls TRT once per iteration; this is intentionally a small cooperative integration, not a second
runtime architecture.

TRT owns the primary `Serial` transport. When `REDIRECT_APPLICATION_SERIAL_TO_SERIAL1` is enabled, wrapped application output is redirected to `Serial1`; that setting is appropriate only for multi-UART boards. When it is disabled, wrapped application `Serial` calls are routed to a no-op sink so an Uno application cannot reconfigure or corrupt TRT's only USB serial stream.

Install PlatformIO into the same Python environment that runs the command:

```powershell
python -m pip install platformio
```

The wrapper uses `truststore` when installed, which is useful on corporate networks that inspect
TLS certificates; it is optional on networks where Python's normal certificate validation works:

```powershell
python -m pip install truststore
```

For ESP32 boards (`BOARD` starting with `esp32`), the uploader stages `boards/esp32/runtime` instead of `boards/arduino/runtime`, plus `trt-core/interfaces` and `trt-core/modules`, and requires `TRT_HAS_STL = 1`. See `boards/esp32/README.md`.
