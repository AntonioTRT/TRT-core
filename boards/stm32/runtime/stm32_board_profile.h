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
#if defined(TRT_BOARD_L476RG)
constexpr char kBoardRevision[] = "STM32L476RG";
#else
constexpr char kBoardRevision[] = "STM32L073RZ";
#endif
constexpr char kFirmwareVersion[] = "0.1.0";
// Chaining, Phase 1: I2C1 on PB8 (SCL, D15) / PB9 (SDA, D14) is chain port 1. Set false if a mode
// needs those pins; the board then never joins a chain.
constexpr bool kChainEnabled = true;
// Chaining diagnostics: report every frame on the I2C link to the host as a CHAIN_LINK event (0x9004),
// shown by `trt listen-verbose`. Up to about two 22-byte events per second per board.
constexpr bool kChainLinkEvents = true;
}  // namespace trt_profile
