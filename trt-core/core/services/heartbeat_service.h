#pragma once

#include <stdint.h>

#include "transports/transport.h"

namespace trt {
namespace core {
namespace services {

// Default heartbeat period. Each heartbeat is a bare 14-byte frame (~14 B/s).
constexpr uint32_t kHeartbeatIntervalMs = 1000;

// Runtime presence indicator: periodically emits an unsolicited board -> host
// frame (FLAGS = event, COMMAND = EventId::kHeartbeat, empty payload).
//
// It is platform independent: the board runtime supplies a millisecond clock
// and calls poll() from its main loop. It does not replace discovery.
class HeartbeatService {
   public:
    using Clock = uint32_t (*)();

    explicit HeartbeatService(Clock now_ms, uint32_t interval_ms = kHeartbeatIntervalMs);

    // Sends one heartbeat if the interval elapsed. The first call sends immediately.
    void poll(transports::ITransport& transport, uint16_t board_id);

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
