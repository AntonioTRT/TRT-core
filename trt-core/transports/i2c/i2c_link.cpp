#include "transports/i2c/i2c_link.h"

// The buffers are handed between the main loop and the I2C interrupt by the volatile ready flags; keep
// the compiler from moving buffer accesses across them (GCC: arm, avr, xtensa).
#define TRT_LINK_BARRIER() __asm__ __volatile__("" ::: "memory")

namespace trt {
namespace transports {

bool I2cLinkTarget::connect() {
    connected_ = true;
    return true;
}

void I2cLinkTarget::disconnect() {
    connected_ = false;
    rx_ready_ = false;
    tx_ready_ = false;
}

bool I2cLinkTarget::send(const uint8_t* data, size_t length) {
    if (!connected_ || length == 0 || length > kLinkMaxFrameSize) {
        return false;
    }
    tx_ready_ = false;  // the interrupt reports no frame while the buffer is rewritten
    TRT_LINK_BARRIER();
    for (size_t index = 0; index < length; ++index) {
        tx_[index] = data[index];
    }
    tx_length_ = length;
    TRT_LINK_BARRIER();
    tx_ready_ = true;
    return true;
}

size_t I2cLinkTarget::receive(uint8_t* buffer, size_t max_length) {
    if (!connected_ || !rx_ready_) {
        return 0;
    }
    const size_t length = rx_frame_length_ <= max_length ? rx_frame_length_ : 0;
    for (size_t index = 0; index < length; ++index) {
        buffer[index] = rx_[index];
    }
    TRT_LINK_BARRIER();
    rx_ready_ = false;  // the interrupt may now accept the next frame
    return length;
}

void I2cLinkTarget::on_start(bool master_reads) {
    reading_ = master_reads;
    read_index_ = 0;
    if (master_reads) {
        status_snapshot_ = tx_ready_ ? tx_length_ : 0;  // both LINK_STATUS bytes describe one state
    } else {
        expect_reg_ = true;
        rx_length_ = 0;
        rx_overflow_ = false;
    }
}

void I2cLinkTarget::on_byte_written(uint8_t value) {
    if (expect_reg_) {
        reg_ = value;
        expect_reg_ = false;
        return;
    }
    if (reg_ != kLinkRegTxFrame || rx_ready_) {
        return;  // not the frame register, or the previous frame is still being processed: dropped
    }
    if (rx_length_ < kLinkMaxFrameSize) {
        rx_[rx_length_++] = value;
    } else {
        rx_overflow_ = true;
    }
}

uint8_t I2cLinkTarget::next_byte_to_read() {
    const size_t index = read_index_++;
    if (reg_ == kLinkRegStatus) {
        if (index == 0) {
            return static_cast<uint8_t>((status_snapshot_ >> 8U) & 0xFFU);
        }
        return index == 1 ? static_cast<uint8_t>(status_snapshot_ & 0xFFU) : 0x00;
    }
    if (reg_ == kLinkRegRxFrame && tx_ready_ && index < tx_length_) {
        return tx_[index];
    }
    return 0xFF;
}

size_t I2cLinkTarget::read_length() const {
    if (reg_ == kLinkRegStatus) {
        return 2;
    }
    return reg_ == kLinkRegRxFrame && tx_ready_ ? tx_length_ : 0;
}

void I2cLinkTarget::on_stop() {
    if (reading_) {
        if (reg_ == kLinkRegRxFrame && tx_ready_ && read_index_ >= tx_length_) {
            tx_ready_ = false;  // the whole frame was read: consumed
        }
        return;
    }
    if (reg_ == kLinkRegTxFrame && !rx_ready_ && rx_length_ > 0 && !rx_overflow_) {
        rx_frame_length_ = rx_length_;
        rx_ready_ = true;
    }
}

}  // namespace transports
}  // namespace trt
