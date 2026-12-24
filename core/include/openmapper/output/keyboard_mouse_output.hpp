#pragma once

#include "openmapper/output/output_sink.hpp"

#include <atomic>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string_view>
#include <unordered_set>

namespace openmapper::output {

// Translates canonical key names ("Space", "W", "Escape", "LShift", etc.) to Win32 VK codes.
std::optional<uint16_t> keyNameToVirtualKey(std::string_view key_name) noexcept;
bool isExtendedVirtualKey(uint16_t vk) noexcept;

// Abstract low-level injector seam so unit tests can simulate SendInput failures & physical overlap.
class IWin32InputInjector {
public:
    virtual ~IWin32InputInjector() = default;
    virtual bool injectKey(uint16_t vk, bool pressed) noexcept = 0;
    virtual bool injectMouseButton(profile::MouseButtonId button, bool pressed) noexcept = 0;
    virtual bool injectMouseMove(int32_t dx, int32_t dy) noexcept = 0;
    virtual bool isKeyPhysicallyDown(uint16_t vk) const noexcept = 0;
};

class KeyboardMouseOutput final : public IOutputSink {
public:
    KeyboardMouseOutput();
    explicit KeyboardMouseOutput(IWin32InputInjector* custom_injector);
    ~KeyboardMouseOutput() override;

    void setKeyState(const std::string& key_code, bool pressed) override;
    void setKeyVkState(uint16_t vk, bool pressed) override;
    void setMouseButtonState(profile::MouseButtonId button, bool pressed) override;
    void moveMouseRelative(int32_t dx, int32_t dy) override;

    void releaseAllOwned() override;
    size_t ownedOutputCount() const noexcept override;
    uint64_t failedInjectionCount() const noexcept override {
        return failed_injections_.load(std::memory_order_relaxed);
    }

private:
    IWin32InputInjector* injector_ = nullptr;
    mutable std::mutex mutex_;
    std::unordered_set<uint16_t> owned_keys_;
    std::unordered_set<uint8_t> owned_mouse_buttons_;
    std::atomic<uint64_t> failed_injections_{0};
};

} // namespace openmapper::output
