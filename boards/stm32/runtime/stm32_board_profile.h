#pragma once

#include <cstdint>

// Platform metadata read by TRT-CLI (`trt board hwid-pins`). Keep these tags next to the values they describe.
// @hwid-pins: D3=PB3 D4=PB5 D5=PB4 D6=PB10
// @board-id: 201
namespace trt_profile {
constexpr uint16_t kBoardId = 201;
constexpr uint32_t kBuildId = 1;
constexpr unsigned long kSerialBaud = 115200UL;
constexpr char kBoardName[] = "am-modulation";
constexpr char kBoardType[] = "STM32";
constexpr char kBoardRevision[] = "STM32L073RZ";
constexpr char kFirmwareVersion[] = "0.1.0";
}  // namespace trt_profile
