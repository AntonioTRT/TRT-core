#pragma once

#include <stdint.h>

// Static identity of the generic ESP32 board. Mirrors boards/stm32/runtime/stm32_board_profile.h.
// Edit these values for a specific ESP32 board; nothing else in the runtime needs to change.
// Platform metadata read by TRT-CLI (`trt board hwid-pins`). Keep these tags next to the values they describe.
// GPIO numbers are not decided yet and HWID is not implemented on ESP32: replace TBD with the real pins.
// @hwid-pins: D3=TBD D4=TBD D5=TBD D6=TBD
// @board-id: 301
namespace trt_profile {
constexpr uint16_t kBoardId = 301;
constexpr uint32_t kBuildId = 1;
constexpr unsigned long kSerialBaud = 115200UL;
constexpr char kBoardName[] = "Generic ESP32";
constexpr char kBoardType[] = "ESP32";
constexpr char kBoardRevision[] = "1.0";
constexpr char kFirmwareVersion[] = "0.1.0";
constexpr char kActiveMode[] = "esp32_discovery";
}  // namespace trt_profile
