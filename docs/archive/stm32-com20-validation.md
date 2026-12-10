# STM32 NUCLEO-L073RZ runtime validation (COM20)

> Status: **OBSOLETE (historical)** - snapshot of 2026-10-29 for the legacy PlatformIO project (address 2). Superseded by the validation record in [../hwid-and-firmware-update.md](../hwid-and-firmware-update.md) and [../platform-status.md](../platform-status.md). Kept for traceability.


Date: 2026-10-29
Scope: validate the existing implementation on the board connected to COM20. No source, package or environment changes were made.

## Summary

TRT-Core is running on the STM32 board on COM20 and TRT-CLI communicates with it. Build, flash and heartbeat validation are not complete. Build and flash are blocked by the toolchain environment. Heartbeat is unverified, not failed.

## Board under test

| Item | Value |
|---|---|
| Port | COM20 (ST-LINK virtual COM port, 115200 8N1) |
| Board type | NUCLEO-L073RZ |
| Board address reported | 2 (`kBoardId = 0x0002`) |
| BOARD_VERSION | unspecified |
| FW_VERSION | 0.1.0 |
| BUILD_ID | 000000 |
| Protocol | 1 |
| Capabilities | SYSTEM, GPIO, DAC, LED |

## 1. Confirmed working functionality

| Area | Command | Result |
|---|---|---|
| Discovery | `trt discover` | 1 board found: `2  NUCLEO-L073RZ  fw=0.1.0  build=000000  via=usb:COM20` |
| Discovery | `trt boards` | Same board listed, ID 2, `usb:COM20` |
| GET_VERSION | `trt stm32 test --port COM20` | `FW_VERSION 0.1.0` |
| GET_ID | `trt board info 2` | Board address 2; `INFO` returns `NUCLEO-L073RZ` |
| GET_CAPABILITIES | `trt board capabilities 2` | system, gpio, dac, led = yes; the others = no |
| GET_BUILD_ID | `trt board info 2` | `BUILD_ID 000000` |
| INFO | `trt stm32 test` / `trt board info 2` | `board_type=NUCLEO-L073RZ, revision=unspecified, firmware=0.1.0, protocol=1, serial=NUCLEO-L073RZ` |
| STATUS | `trt board status 2` | `ready` |
| PING | `trt stm32 test` | `ACK (0x8001)` |
| Transport | `trt stm32 test --port COM20` | All six protocol commands completed successfully |

Conclusion: the board boots, the TRT-Core runtime starts, the serial transport works, and TRT-CLI can discover and query it. No runtime or communication errors were observed.

## 2. Unverified functionality

| Area | Status | Notes |
|---|---|---|
| Heartbeat reception | Not verified | `trt listen` and `trt board listen 2` each ran for 20 s with no heartbeat output. See the analysis below. This is not evidence of a fault. |
| Current source on hardware | Not verified | The current TRT-core source has not been built or flashed. |
| Listen argument order | Partly tested | Only `trt board listen 2` was run. The order `trt board <id> listen` from the task text was not run. |
| Discovery after heartbeat | Not verified | Whether discovery still works with heartbeat frames on the line can only be checked with a heartbeat-capable image. |

### Heartbeat: does the flashed firmware include it?

Cannot be determined from the board. Evidence:

- Heartbeat was added to the STM32 runtime in commit `07b9d8d` ("added hearthbeat", 2026-10-29 12:38). The previous STM32 commit, `618172d`, has none of it. The change adds `HeartbeatService`, the `0x9001` event ID, and the `heartbeat_` member and `poll()` call in `stm32_runtime.cpp` / `.h`.
- The identity data the board returns is identical in the source before and after that commit. Both versions have `kBoardId = 0x0002`, firmware `"0.1.0"`, build ID `0`, and the same capability registrations. FW_VERSION, BUILD_ID, ID and CAPABILITIES therefore cannot tell a pre-heartbeat image from a post-heartbeat one.
- `BUILD_ID 000000` is the STM32 default. The STM32 runtime is built with build ID `0`, and no entry in `build_registry.csv` corresponds to an STM32 flash. The ID gives no revision information.
- No build artifacts exist in `TRT-stm32/.pio/` (only `project.checksum`), so the flash time of the image on the board is unknown.
- By `../event-system.md`, an image with heartbeat emits `0x9001` about once per second, starting at the first runtime poll after boot. A 20 s listen window would have shown it.

Conclusion: the observed silence is consistent with a pre-heartbeat image (flashed before 2026-10-29 12:38, or from the 2026-10-28 commit). It is also consistent with a heartbeat or listen-path defect. The two cannot be separated without flashing the current source. No runtime issue is concluded.

## 3. Environment and toolchain blockers

| Blocker | Detail |
|---|---|
| PlatformIO `ststm32` platform not installed | `trt flash stm32 --port COM20` and `pio run` in `TRT-stm32` both stop at `Platform Manager: Installing ststm32` with `HTTPClientError`. `~/.platformio` has no `platforms` or `packages` directories. |
| Platform download fails | Probably corporate SSL inspection. `tools/README.md` documents `truststore` as the workaround. |
| `truststore` not installed | `python -c "import truststore"` raises `ModuleNotFoundError`. By decision, no packages are installed, the Python environment is not modified, and no toolchains are downloaded. |

Build and flash validation is considered blocked by the existing environment. No firmware was written to the board; the image on the board is unchanged.

## Remaining steps for full validation

1. Provide an environment where the `ststm32` platform and toolchain are available (outside the scope of this validation).
2. Build and flash the current TRT-stm32 source to COM20 with `trt flash stm32 --port COM20`.
3. Re-run discovery and the `trt stm32 test --port COM20` checks.
4. Run `trt listen` and `trt board listen 2`. Expect a `HEARTBEAT` event from board 2 about once per second.
5. If no heartbeat appears with a confirmed current build, investigate the heartbeat path or the CLI listen path. Not before.
