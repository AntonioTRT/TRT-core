#include "core/services/hwid_monitor.h"

namespace trt {
namespace core {
namespace services {

HwidMonitor::HwidMonitor(Reader read_raw, Clock now_ms, uint32_t interval_ms, uint8_t stable_samples)
    : read_raw_(read_raw), now_ms_(now_ms), interval_ms_(interval_ms), stable_samples_(stable_samples) {}

bool HwidMonitor::poll(board::BoardContext& context) {
    if (read_raw_ == nullptr || now_ms_ == nullptr) {
        return false;
    }
    const uint32_t now = now_ms_();
    if (started_ && static_cast<uint32_t>(now - last_sample_ms_) < interval_ms_) {
        return false;
    }
    started_ = true;
    last_sample_ms_ = now;

    const uint16_t sample = read_raw_();
    if (agreeing_ != 0 && sample == candidate_) {
        if (agreeing_ < stable_samples_) {
            ++agreeing_;
        }
    } else {
        candidate_ = sample;
        agreeing_ = 1;
    }
    if (agreeing_ < stable_samples_) {
        return false;
    }
    if (context.has_hwid() && context.hwid() == candidate_) {
        return false;
    }
    context.set_hwid(candidate_);
    return true;
}

}  // namespace services
}  // namespace core
}  // namespace trt
