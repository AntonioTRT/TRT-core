#pragma once

#include <stdint.h>

#include "transports/transport.h"

namespace trt {
namespace core {
namespace services {

// Default heartbeat period. Frames are 14 bytes, or 16 bytes with an HWID payload.
constexpr uint32_t kHeartbeatIntervalMs = 1000;

// Runtime presence indicator: periodically emits an unsolicited board -> host
// frame (FLAGS = event, COMMAND = EventId::kHeartbeat). An optional HWID is
// carried as two big-endian bytes; omitting it preserves the original payload.
//
// It is platform independent: the board runtime supplies a millisecond clock
// and calls poll() from its main loop. It does not replace discovery.
class HeartbeatService {
   public:
    using Clock = uint32_t (*)();

    explicit HeartbeatService(Clock now_ms, uint32_t interval_ms = kHeartbeatIntervalMs);

    // Sends one heartbeat if the interval elapsed. The first call sends immediately.
    void poll(transports::ITransport& transport, uint16_t board_id, bool has_hwid = false, uint16_t hwid = 0);

    // Makes the next poll() send at once (e.g. after the HWID changed), then the period resumes.
    void send_now();

   private:
    Clock now_ms_;
    uint32_t interval_ms_;
    uint32_t last_sent_ms_ = 0;
    uint16_t sequence_ = 0;
    bool started_ = false;
};

}  // namespace services
}  // namespace core
}  // namespace trt
