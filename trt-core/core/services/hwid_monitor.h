#pragma once

#include <stdint.h>

#include "core/board/board_context.h"

namespace trt {
namespace core {
namespace services {

// Sampling period and debounce of the running HWID re-check.
constexpr uint32_t kHwidSampleIntervalMs = 100;
constexpr uint8_t kHwidStableSamples = 3;  // a change is accepted after ~300 ms of identical reads

// Re-reads the daughter-board HWID while the board runs, so a hardware change is noticed without a
// reset. The platform supplies one raw sample of the ID lines (pins already configured at boot) and
// the millisecond clock it gives HeartbeatService. A new value is committed to the BoardContext
// (what the HWID query 0x000B and the heartbeat report) only after kHwidStableSamples identical
// samples, so a contact that bounces while a daughter board is plugged in is ignored.
//
// Reporting only: the running mode is not stopped on a change (see docs/modes.md, "MATCH / MISMATCH
// behaviour", for the planned Base Mode fallback).
class HwidMonitor {
   public:
    using Clock = uint32_t (*)();
    using Reader = uint16_t (*)();

    HwidMonitor(Reader read_raw, Clock now_ms, uint32_t interval_ms = kHwidSampleIntervalMs,
                uint8_t stable_samples = kHwidStableSamples);

    // Takes one sample when the interval elapsed. Returns true when a different stable HWID was
    // committed to ``context`` (the caller then sends a heartbeat at once).
    bool poll(board::BoardContext& context);

   private:
    Reader read_raw_;
    Clock now_ms_;
    uint32_t interval_ms_;
    uint8_t stable_samples_;
    uint32_t last_sample_ms_ = 0;
    bool started_ = false;
    uint16_t candidate_ = 0;
    uint8_t agreeing_ = 0;
};

}  // namespace services
}  // namespace core
}  // namespace trt
