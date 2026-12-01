// Chaining, Phase 1: a master and a slave wired back to back through an in-memory I2C bus.
// Exercises the real I2cLinkTarget (driven like the platform interrupt), ChainMaster, ChainState and
// the dispatcher with SystemService + chain commands. Build: CMake target trt_chain_tests.

#include <cassert>
#include <cstdint>
#include <memory>
#include <vector>

#include "core/board/board_context.h"
#include "core/chain/chain_service.h"
#include "core/dispatcher/command_dispatcher.h"
#include "core/dispatcher/command_registry.h"
#include "core/protocol/encoder.h"
#include "core/protocol/identifiers.h"
#include "core/protocol/parser.h"
#include "core/services/system_service.h"
#include "transports/i2c/i2c_link.h"

namespace {

uint32_t g_now = 0;
uint32_t clock_ms() { return g_now; }

class NullTransport : public trt::transports::ITransport {
   public:
    bool connect() override { return true; }
    void disconnect() override {}
    bool send(const uint8_t*, size_t) override { return true; }
    size_t receive(uint8_t*, size_t) override { return 0; }
};

trt::core::board::BoardContext make_context(uint16_t board_id) {
    trt::core::board::BoardInfo info;
    info.board_id = board_id;
    return trt::core::board::BoardContext(info, trt::core::capabilities::CapabilityManager{},
                                          std::make_shared<NullTransport>(), trt::modules::ModuleManager{});
}

// A board's TRT side: dispatcher + link target, served like the STM32 runtime's poll() does.
struct Node {
    explicit Node(uint16_t board_id) : dispatcher(registry), context(make_context(board_id)) {
        trt::core::services::SystemService{}.register_commands(registry);
        trt::core::chain::register_chain_commands(registry);
        link.connect();
    }

    void serve() {
        uint8_t raw[trt::transports::kLinkMaxFrameSize];
        const size_t length = link.receive(raw, sizeof(raw));
        if (length == 0) {
            return;
        }
        const auto parsed = parser.parse(std::vector<uint8_t>(raw, raw + length));
        assert(parsed.ok);
        const auto result = dispatcher.dispatch(parsed.frame, context);
        trt::core::protocol::Frame reply;
        reply.sync = trt::core::protocol::kSyncWord;
        reply.version = trt::core::protocol::kProtocolWireVersion;
        reply.board_id = context.address();
        reply.seq_id = parsed.frame.seq_id;
        if (result.error == trt::core::errors::ErrorCode::kNone) {
            reply.command = result.response_id;
            reply.payload = result.payload;
        } else {
            reply.command = static_cast<uint16_t>(trt::core::protocol::ResponseId::kNack);
        }
        const auto encoded = encoder.encode(reply);
        link.send(encoded.data(), encoded.size());
    }

    trt::core::dispatcher::CommandRegistry registry;
    trt::core::dispatcher::CommandDispatcher dispatcher;
    trt::core::board::BoardContext context;
    trt::transports::I2cLinkTarget link;
    trt::core::protocol::ProtocolParser parser;
    trt::core::protocol::ProtocolEncoder encoder;
};

// The master's I2C controller. A target at 0x10 is present while ``slave`` is set; the slave runs its
// main loop right after every write, as it would between two master polls.
class FakeBus : public trt::interfaces::II2c {
   public:
    bool write(uint8_t address, const uint8_t* data, std::size_t length) override {
        if (slave == nullptr || address != trt::core::board::kChainLinkAddress) {
            return false;  // address NACK
        }
        slave->link.on_start(false);
        for (std::size_t index = 0; index < length; ++index) {
            slave->link.on_byte_written(data[index]);
        }
        slave->link.on_stop();
        slave->serve();
        return true;
    }
    bool read(uint8_t address, uint8_t* data, std::size_t length) override {
        if (slave == nullptr || address != trt::core::board::kChainLinkAddress) {
            return false;
        }
        slave->link.on_start(true);
        for (std::size_t index = 0; index < length; ++index) {
            data[index] = slave->link.next_byte_to_read();
        }
        slave->link.on_stop();
        return true;
    }
    Node* slave = nullptr;
};

// Runs the master for ``ms`` milliseconds in 1 ms steps; returns how many polls reported a change.
int run(trt::core::chain::ChainMaster& master, Node& node, uint32_t ms) {
    int changes = 0;
    for (uint32_t step = 0; step < ms; ++step) {
        ++g_now;
        changes += master.poll(node.context) ? 1 : 0;
    }
    return changes;
}

}  // namespace

int main() {
    using trt::core::board::RuntimeRole;
    using trt::core::board::TransportType;

    // Address model: x01 standalone, x02..x09 chained behind master x01. Parent derived from the address.
    {
        using namespace trt::core::board;
        assert(node_address_for_port(201, 1) == 202 && node_address_for_port(201, 2) == 203);
        assert(node_address_for_port(101, 1) == 102 && node_address_for_port(301, 8) == 309);
        assert(!is_chained_address(201) && is_chained_address(202) && is_chained_address(309));
        assert(!is_chained_address(210) && !is_chained_address(0x1100));
        assert(parent_address(202) == 201 && parent_address(109) == 101 && parent_address(201) == 0);
    }

    // Role and transport are derived: STANDALONE by default, MASTER only with a board assigned below.
    {
        trt::core::board::ChainState chain;
        assert(chain.role() == RuntimeRole::kStandalone && chain.transport() == TransportType::kUart);
        assert(chain.note_host_session() && !chain.note_host_session());
        assert(chain.role() == RuntimeRole::kStandalone);  // a host, but nothing chained yet
        assert(!chain.assign(202));                       // a board with a host refuses an address
        chain.set_downstream(1, 202, 301);
        assert(chain.role() == RuntimeRole::kMaster && chain.downstream_count() == 1);
        chain.clear_downstream(1);
        assert(chain.role() == RuntimeRole::kStandalone);

        trt::core::board::ChainState fresh;
        assert(!fresh.assign(0) && !fresh.assign(201) && !fresh.assign(0x1100));  // only x02..x09
        assert(fresh.assign(202));
        assert(fresh.role() == RuntimeRole::kSlave && fresh.transport() == TransportType::kI2c);
        assert(fresh.assigned_address() == 202 && fresh.parent() == 201);
        assert(!fresh.note_host_session());  // an assigned slave stays a slave
    }

    Node master_node(201);
    Node slave_node(301);
    FakeBus bus;
    trt::core::chain::ChainMaster master(clock_ms);
    master.add_port(1, bus);

    // No host session yet: no bus traffic, nothing assigned.
    bus.slave = &slave_node;
    assert(run(master, master_node, 1500) == 0);
    assert(slave_node.context.chain().role() == RuntimeRole::kStandalone);

    // Host session, nothing attached: discovery finds nobody; the board stays STANDALONE.
    master_node.context.chain().note_host_session();
    bus.slave = nullptr;
    assert(run(master, master_node, 3000) == 0);
    assert(master_node.context.chain().downstream(1).address == 0);
    assert(master_node.context.node().role == RuntimeRole::kStandalone);

    // A board appears: PING (broadcast) -> ACK -> CHAIN_ASSIGN_ID 202 -> ACK. It answers as 202 from now on.
    bus.slave = &slave_node;
    assert(run(master, master_node, 1100) == 1);
    {
        const trt::core::board::NodeRuntime slave = slave_node.context.node();
        assert(slave.address == 202 && slave.role == RuntimeRole::kSlave);
        assert(slave.transport == TransportType::kI2c && slave.parent == 201);
        const trt::core::board::NodeRuntime top = master_node.context.node();
        assert(top.address == 201 && top.role == RuntimeRole::kMaster);
        assert(top.transport == TransportType::kUart && top.parent == 0);
    }
    assert(master_node.context.chain().downstream(1).address == 202);
    assert(master_node.context.chain().downstream(1).static_address == 301);

    // Present: the periodic PING keeps it, no further change.
    assert(run(master, master_node, 5000) == 0);
    assert(master_node.context.chain().downstream(1).address == 202);

    // CHAIN_TOPOLOGY: role, transport, address, parent, then port 1 -> 202 (was 301).
    {
        trt::core::protocol::Frame query;
        query.command = static_cast<uint16_t>(trt::core::protocol::CommandId::kChainTopology);
        auto result = master_node.dispatcher.dispatch(query, master_node.context);
        assert(result.error == trt::core::errors::ErrorCode::kNone);
        assert(result.payload ==
               std::vector<uint8_t>({0x01, 0x00, 0x00, 0xC9, 0x00, 0x00, 0x01, 0x00, 0xCA, 0x01, 0x2D}));
        result = slave_node.dispatcher.dispatch(query, slave_node.context);
        assert(result.payload == std::vector<uint8_t>({0x02, 0x01, 0x00, 0xCA, 0x00, 0xC9}));
    }

    // Removed: three missed PINGs free the port (back to STANDALONE); plugged again: 202 again.
    bus.slave = nullptr;
    assert(run(master, master_node, 3100) == 1);
    assert(master_node.context.chain().downstream(1).address == 0);
    assert(master_node.context.node().role == RuntimeRole::kStandalone);
    bus.slave = &slave_node;
    assert(run(master, master_node, 1100) == 1);
    assert(master_node.context.chain().downstream(1).address == 202);
    assert(master_node.context.chain().downstream(1).static_address == 202);  // it already had 202

    // Two boards with a host on one link: the assignment is refused (NACK) and nothing is recorded.
    {
        Node other_master(101);
        other_master.context.chain().note_host_session();
        Node lone_master(301);
        lone_master.context.chain().note_host_session();
        FakeBus shared;
        shared.slave = &other_master;
        trt::core::chain::ChainMaster dual(clock_ms);
        dual.add_port(1, shared);
        assert(run(dual, lone_master, 3000) == 0);
        assert(lone_master.context.chain().downstream(1).address == 0);
        assert(other_master.context.node().role == RuntimeRole::kStandalone);
        assert(other_master.context.node().address == 101);
    }

    // Link target: a frame written while the previous one is unprocessed is dropped, not merged.
    {
        trt::transports::I2cLinkTarget link;
        link.connect();
        const uint8_t first[] = {trt::transports::kLinkRegTxFrame, 0xAA, 0x55};
        const uint8_t second[] = {trt::transports::kLinkRegTxFrame, 0x01};
        for (const auto* frame : {first, second}) {
            link.on_start(false);
            for (size_t index = 0; index < (frame == first ? sizeof(first) : sizeof(second)); ++index) {
                link.on_byte_written(frame[index]);
            }
            link.on_stop();
        }
        uint8_t out[8]{};
        assert(link.receive(out, sizeof(out)) == 2 && out[0] == 0xAA && out[1] == 0x55);
        assert(link.receive(out, sizeof(out)) == 0);
    }

    return 0;
}
