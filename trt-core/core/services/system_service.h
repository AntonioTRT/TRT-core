#pragma once

#include "core/dispatcher/command_registry.h"

namespace trt {
namespace core {
namespace services {

class SystemService {
   public:
    void register_commands(dispatcher::CommandRegistry& registry) const;

    // HWID query (0x000B). Opt-in: only runtimes that read a hardware ID register it.
    void register_hwid_command(dispatcher::CommandRegistry& registry) const;

    // ANALOG_READ query (0x000C). Opt-in: runtimes whose modes can publish analog readings register it
    // and give the BoardContext an AnalogSource.
    void register_analog_command(dispatcher::CommandRegistry& registry) const;
};

}  // namespace services
}  // namespace core
}  // namespace trt