#pragma once

#include <cstdint>

namespace trt_profile {
constexpr uint16_t kBoardId = 201;
constexpr uint32_t kBuildId = 1;
constexpr unsigned long kSerialBaud = 115200UL;
constexpr char kBoardName[] = "am-modulation";
constexpr char kBoardType[] = "STM32";
constexpr char kBoardRevision[] = "STM32L073RZ";
constexpr char kFirmwareVersion[] = "0.1.0";
}  // namespace trt_profile
