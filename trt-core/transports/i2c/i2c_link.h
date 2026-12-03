#pragma once

#include <stddef.h>
#include <stdint.h>

#include "core/config/features.h"
#include "transports/transport.h"

// TRT over I2C, target (slave) side: TRT_CHAINING_SPEC_v0.1 section 14.1. TRT V0.1 frames travel
// unchanged; the link is a three-register interface at the segment-local address 0x10:
//
//   0x00 LINK_STATUS  read   2 bytes big-endian: length of the pending board -> master frame (0 = none)
//   0x01 RX_FRAME     read   the pending frame (length from LINK_STATUS); fully read = consumed
//   0x02 TX_FRAME     write  one complete frame from the master
//
// Every transfer starts with a write of the register number; a read continues from the register last
// written. This class holds the platform-independent part. The platform's I2C target interrupt calls
// the on_*() hooks; the board runtime uses it as an ITransport: receive() returns one whole frame from
// the master, send() publishes the reply. Not implemented yet (later phases): INT_N, CRC.

namespace trt {
namespace transports {

constexpr uint8_t kLinkRegStatus = 0x00;
constexpr uint8_t kLinkRegRxFrame = 0x01;
constexpr uint8_t kLinkRegTxFrame = 0x02;
// Spec 14.1 (v0.1): 128 bytes, or less where the runtime's own frame limit is smaller (Uno: 64).
constexpr size_t kLinkMaxFrameSize = TRT_MAX_FRAME_SIZE < 128 ? TRT_MAX_FRAME_SIZE : 128;

class I2cLinkTarget : public ITransport {
   public:
    // ITransport (main loop). Each receive() returns at most one complete frame.
    bool connect() override;
    void disconnect() override;
    bool send(const uint8_t* data, size_t length) override;
    size_t receive(uint8_t* buffer, size_t max_length) override;

    // I2C target hooks (interrupt context). ``master_reads`` is the direction bit of the address byte.
    void on_start(bool master_reads);
    void on_byte_written(uint8_t value);
    uint8_t next_byte_to_read();
    // Bytes the current read can return (after on_start(true)): 2 for LINK_STATUS, the pending frame
    // length for RX_FRAME. For target drivers that must hand over the whole reply at once (Arduino Wire).
    size_t read_length() const;
    void on_stop();

   private:
    bool connected_ = false;
    // master -> board
    uint8_t rx_[kLinkMaxFrameSize]{};
    size_t rx_length_ = 0;
    volatile size_t rx_frame_length_ = 0;
    volatile bool rx_ready_ = false;  // a frame waits for receive(); new writes are dropped meanwhile
    bool rx_overflow_ = false;
    // board -> master
    uint8_t tx_[kLinkMaxFrameSize]{};
    volatile size_t tx_length_ = 0;
    volatile bool tx_ready_ = false;
    // transfer state
    uint8_t reg_ = kLinkRegStatus;
    bool expect_reg_ = false;
    bool reading_ = false;
    size_t read_index_ = 0;
    size_t status_snapshot_ = 0;
};

}  // namespace transports
}  // namespace trt
