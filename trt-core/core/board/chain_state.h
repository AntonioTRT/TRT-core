#pragma once

#include <stdint.h>

// TRT runtime model for addressing, roles and transports (docs/addressing.md). Header-only and STL-free
// so every runtime (Uno included) carries it in BoardContext; only runtimes with an I2C link (STM32
// today) ever leave the defaults.
//
// Three identifiers, never mixed:
//   - TRT address (101, 201, 202, ...): what users, the CLI and the BOARD_ID field use.
//   - I2C link address (0x10) and the discovery broadcast (0xFFFF): internal to TRT-Core, never shown.
//   - HWID: the daughter board's function. Never used to derive an address.
//
// TRT address model (frozen):
//   x01       standalone / USB-connected board (101 Arduino, 201 STM32, 301 ESP32)
//   x02..x09  chained boards of master x01: the board on I2C port p gets x01 + p (201 -> 202, 203, ...)
//
// Not implemented yet: routing host commands to chained boards, forwarding, multi-hop, remote update.

namespace trt {
namespace core {
namespace board {

// What the board is in a chain. Derived from the chain state, so it can never disagree with it.
enum class RuntimeRole : uint8_t {
    kStandalone = 0,  // not part of a chain (the default; a USB board with nothing assigned below it)
    kMaster = 1,      // host session on UART and at least one chained board assigned below it
    kSlave = 2,       // assigned an address by its master over I2C
};

// How the host reaches a board.
enum class TransportType : uint8_t {
    kUart = 0,  // directly: the board's own serial port (USB serial, COM9)
    kI2c = 1,   // through its parent master's I2C port
};

// Everything a future `trt board info` needs about a board's place in the system.
struct NodeRuntime {
    uint16_t address = 0;  // TRT address the board answers with
    RuntimeRole role = RuntimeRole::kStandalone;
    TransportType transport = TransportType::kUart;
    uint16_t parent = 0;   // address of the master a chained board sits behind; 0 = none
};

// I2C address of the TRT node link on every segment (spec D-07). Internal: never shown to users.
constexpr uint8_t kChainLinkAddress = 0x10;

// Ports a master can serve: x02..x09, i.e. port 1..8.
constexpr uint8_t kMaxDownstreamPorts = 8;
constexpr uint16_t kAddressBlock = 100;  // 101, 201, 301: one block of x01..x09 per standalone address

// Address of the board on port 1..8 of ``master_address``: master + port (201 -> 202 on port 1).
// Deterministic (same board, same port, same address) and unique per master.
constexpr uint16_t node_address_for_port(uint16_t master_address, uint8_t port) {
    return static_cast<uint16_t>(master_address + port);
}

// True for a chained-board address (x02..x09) under the model above.
constexpr bool is_chained_address(uint16_t address) {
    return address % kAddressBlock >= 2 && address % kAddressBlock <= 1 + kMaxDownstreamPorts;
}

// Parent master of a chained address: 202 -> 201. 0 for a standalone address.
constexpr uint16_t parent_address(uint16_t address) {
    return is_chained_address(address) ? static_cast<uint16_t>(address - address % kAddressBlock + 1) : 0;
}

// One board on a downstream port, as seen by its master.
struct ChainNode {
    uint16_t address = 0;         // TRT address assigned by the master; 0 = port empty
    uint16_t static_address = 0;  // the board's own address before assignment (from its PING reply)
};

class ChainState {
   public:
    // Role and transport, derived from the state below.
    RuntimeRole role() const {
        if (assigned_address_ != 0) {
            return RuntimeRole::kSlave;
        }
        return host_session_ && downstream_count() > 0 ? RuntimeRole::kMaster : RuntimeRole::kStandalone;
    }
    TransportType transport() const { return assigned_address_ != 0 ? TransportType::kI2c : TransportType::kUart; }
    uint16_t assigned_address() const { return assigned_address_; }  // 0 unless slave
    uint16_t parent() const { return parent_; }                      // 0 unless slave

    // A host talks to this board over UART. The board then masters its I2C ports (discovery runs) and
    // stops listening for a master. Ignored by a slave (two masters: handled in a later phase).
    bool host_session() const { return host_session_; }
    bool note_host_session() {
        if (host_session_ || assigned_address_ != 0) {
            return false;
        }
        host_session_ = true;
        return true;
    }

    // CHAIN_ASSIGN_ID received over I2C. Only a chained address (x02..x09) is accepted, and never by a
    // board with a host session (it is, or is about to be, a master itself).
    bool assign(uint16_t address) {
        if (host_session_ || !is_chained_address(address)) {
            return false;
        }
        assigned_address_ = address;
        parent_ = parent_address(address);
        return true;
    }

    // Master side: the board on downstream port 1..kMaxDownstreamPorts.
    const ChainNode& downstream(uint8_t port) const { return downstream_[index(port)]; }
    void set_downstream(uint8_t port, uint16_t address, uint16_t static_address) {
        downstream_[index(port)].address = address;
        downstream_[index(port)].static_address = static_address;
    }
    void clear_downstream(uint8_t port) { set_downstream(port, 0, 0); }
    uint8_t downstream_count() const {
        uint8_t count = 0;
        for (const ChainNode& node : downstream_) {
            count += node.address != 0 ? 1 : 0;
        }
        return count;
    }

   private:
    static uint8_t index(uint8_t port) { return port >= 1 && port <= kMaxDownstreamPorts ? port - 1 : 0; }

    bool host_session_ = false;
    uint16_t assigned_address_ = 0;
    uint16_t parent_ = 0;
    ChainNode downstream_[kMaxDownstreamPorts]{};
};

}  // namespace board
}  // namespace core
}  // namespace trt
