#pragma once

#include "core/dispatcher/command_registry.h"

namespace trt {
namespace core {
namespace services {

class SystemService {
   public:
    void register_commands(dispatcher::CommandRegistry& registry) const;

    // HWID query (0x000B). Opt-in: only runtimes that read a hardware ID register it, which keeps
    // the Uno's 12-entry handler table unchanged.
    void register_hwid_command(dispatcher::CommandRegistry& registry) const;
};

}  // namespace services
}  // namespace core
}  // namespace trt