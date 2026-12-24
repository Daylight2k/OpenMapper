#pragma once

#include "openmapper/output/output_sink.hpp"

#include <cstdint>
#include <mutex>
#include <optional>
#include <string_view>
#include <unordered_set>

namespace openmapper::output {

// Translates canonical key names ("Space", "W", "Escape", "LShift", etc.) to Win32 VK codes.
std::optional<uint16_t> keyNameToVirtualKey(std::string_view key_name) noexcept;

class KeyboardMouseOutput final : public IOutputSink {
public:
    KeyboardMouseOutput() = default;
    ~KeyboardMouseOutput() override;

    void setKeyState(const std::string& key_code, bool pressed) override;
    void setMouseButtonState(profile::MouseButtonId button, bool pressed) override;
    void moveMouseRelative(int32_t dx, int32_t dy) override;

    void releaseAllOwned() override;
    size_t ownedOutputCount() const noexcept override;

private:
    void sendKeyVk(uint16_t vk, bool pressed);
    void sendMouseBtn(profile::MouseButtonId button, bool pressed);

    mutable std::mutex mutex_;
    std::unordered_set<uint16_t> owned_keys_;
    std::unordered_set<uint8_t> owned_mouse_buttons_;
};

} // namespace openmapper::output
