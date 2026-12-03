#pragma once

#include "core/dispatcher/command_registry.h"

namespace trt {
namespace core {
namespace chain {

// CHAIN_ASSIGN_ID (0x0020, received by a slave over its I2C link) and CHAIN_TOPOLOGY (0x0021, read-only
// host query). Registered only by runtimes with an I2C link (STM32, Arduino Uno). Builds with and
// without STL.
void register_chain_commands(dispatcher::CommandRegistry& registry);

}  // namespace chain
}  // namespace core
}  // namespace trt
