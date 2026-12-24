#pragma once

#include "openmapper/profile/profile.hpp"

#include <cstdint>
#include <string>

namespace openmapper::output {

class IOutputSink {
public:
    virtual ~IOutputSink() = default;

    virtual void setKeyState(const std::string& key_code, bool pressed) = 0;
    virtual void setKeyVkState(uint16_t vk, bool pressed) { (void)vk; (void)pressed; }
    virtual void setMouseButtonState(profile::MouseButtonId button, bool pressed) = 0;
    virtual void moveMouseRelative(int32_t dx, int32_t dy) = 0;

    // Mandatory safety invariant (Spec §13.1): release all keys/buttons owned by OpenMapper.
    virtual void releaseAllOwned() = 0;
    virtual size_t ownedOutputCount() const noexcept = 0;
    virtual uint64_t failedInjectionCount() const noexcept { return 0; }
};

} // namespace openmapper::output
