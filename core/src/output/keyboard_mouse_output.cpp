#include "openmapper/output/keyboard_mouse_output.hpp"

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

#include <spdlog/spdlog.h>

#include <cctype>
#include <string>

namespace openmapper::output {

namespace {

class Win32SendInputInjector final : public IWin32InputInjector {
public:
    bool injectKey(uint16_t vk, bool pressed) noexcept override {
        INPUT input{};
        input.type = INPUT_KEYBOARD;
        input.ki.wVk = vk;
        input.ki.wScan = static_cast<WORD>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
        DWORD flags = pressed ? 0u : KEYEVENTF_KEYUP;
        if (isExtendedVirtualKey(vk)) {
            flags |= KEYEVENTF_EXTENDEDKEY;
        }
        input.ki.dwFlags = flags;
        return SendInput(1, &input, sizeof(INPUT)) == 1;
    }

    bool injectMouseButton(profile::MouseButtonId button, bool pressed) noexcept override {
        INPUT input{};
        input.type = INPUT_MOUSE;
        switch (button) {
            case profile::MouseButtonId::Left:
                input.mi.dwFlags = pressed ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP;
                break;
            case profile::MouseButtonId::Right:
                input.mi.dwFlags = pressed ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP;
                break;
            case profile::MouseButtonId::Middle:
                input.mi.dwFlags = pressed ? MOUSEEVENTF_MIDDLEDOWN : MOUSEEVENTF_MIDDLEUP;
                break;
            case profile::MouseButtonId::X1:
                input.mi.dwFlags = pressed ? MOUSEEVENTF_XDOWN : MOUSEEVENTF_XUP;
                input.mi.mouseData = XBUTTON1;
                break;
            case profile::MouseButtonId::X2:
                input.mi.dwFlags = pressed ? MOUSEEVENTF_XDOWN : MOUSEEVENTF_XUP;
                input.mi.mouseData = XBUTTON2;
                break;
        }
        return SendInput(1, &input, sizeof(INPUT)) == 1;
    }

    bool injectMouseMove(int32_t dx, int32_t dy) noexcept override {
        if (dx == 0 && dy == 0) return true;
        INPUT input{};
        input.type = INPUT_MOUSE;
        input.mi.dx = dx;
        input.mi.dy = dy;
        input.mi.dwFlags = MOUSEEVENTF_MOVE;
        return SendInput(1, &input, sizeof(INPUT)) == 1;
    }

    bool isKeyPhysicallyDown(uint16_t vk) const noexcept override {
        return (GetAsyncKeyState(static_cast<int>(vk)) & 0x8000) != 0;
    }
};

Win32SendInputInjector& defaultWin32Injector() noexcept {
    static Win32SendInputInjector instance;
    return instance;
}

} // namespace

bool isExtendedVirtualKey(uint16_t vk) noexcept {
    switch (vk) {
        case VK_RCONTROL:
        case VK_RMENU:
        case VK_INSERT:
        case VK_DELETE:
        case VK_HOME:
        case VK_END:
        case VK_PRIOR:
        case VK_NEXT:
        case VK_UP:
        case VK_DOWN:
        case VK_LEFT:
        case VK_RIGHT:
            return true;
        default:
            return false;
    }
}

std::optional<uint16_t> keyNameToVirtualKey(std::string_view name) noexcept {
    if (name.empty()) return std::nullopt;

    if (name.size() == 1) {
        const unsigned char c = static_cast<unsigned char>(name[0]);
        if (c >= 'a' && c <= 'z') return static_cast<uint16_t>(std::toupper(c));
        if (c >= 'A' && c <= 'Z') return static_cast<uint16_t>(c);
        if (c >= '0' && c <= '9') return static_cast<uint16_t>(c);
    }

    if (name == "Space") return static_cast<uint16_t>(VK_SPACE);
    if (name == "Enter" || name == "Return") return static_cast<uint16_t>(VK_RETURN);
    if (name == "Escape" || name == "Esc") return static_cast<uint16_t>(VK_ESCAPE);
    if (name == "Tab") return static_cast<uint16_t>(VK_TAB);
    if (name == "Backspace") return static_cast<uint16_t>(VK_BACK);
    if (name == "LShift" || name == "Shift") return static_cast<uint16_t>(VK_LSHIFT);
    if (name == "RShift") return static_cast<uint16_t>(VK_RSHIFT);
    if (name == "LCtrl" || name == "Ctrl") return static_cast<uint16_t>(VK_LCONTROL);
    if (name == "RCtrl") return static_cast<uint16_t>(VK_RCONTROL);
    if (name == "LAlt" || name == "Alt") return static_cast<uint16_t>(VK_LMENU);
    if (name == "RAlt") return static_cast<uint16_t>(VK_RMENU);
    if (name == "Up") return static_cast<uint16_t>(VK_UP);
    if (name == "Down") return static_cast<uint16_t>(VK_DOWN);
    if (name == "Left") return static_cast<uint16_t>(VK_LEFT);
    if (name == "Right") return static_cast<uint16_t>(VK_RIGHT);
    if (name == "Delete") return static_cast<uint16_t>(VK_DELETE);
    if (name == "Insert") return static_cast<uint16_t>(VK_INSERT);
    if (name == "Home") return static_cast<uint16_t>(VK_HOME);
    if (name == "End") return static_cast<uint16_t>(VK_END);
    if (name == "PageUp") return static_cast<uint16_t>(VK_PRIOR);
    if (name == "PageDown") return static_cast<uint16_t>(VK_NEXT);
    if (name == "F1") return static_cast<uint16_t>(VK_F1);
    if (name == "F2") return static_cast<uint16_t>(VK_F2);
    if (name == "F3") return static_cast<uint16_t>(VK_F3);
    if (name == "F4") return static_cast<uint16_t>(VK_F4);
    if (name == "F5") return static_cast<uint16_t>(VK_F5);
    if (name == "F6") return static_cast<uint16_t>(VK_F6);
    if (name == "F7") return static_cast<uint16_t>(VK_F7);
    if (name == "F8") return static_cast<uint16_t>(VK_F8);
    if (name == "F9") return static_cast<uint16_t>(VK_F9);
    if (name == "F10") return static_cast<uint16_t>(VK_F10);
    if (name == "F11") return static_cast<uint16_t>(VK_F11);
    if (name == "F12") return static_cast<uint16_t>(VK_F12);
    return std::nullopt;
}

KeyboardMouseOutput::KeyboardMouseOutput()
    : injector_(&defaultWin32Injector()) {}

KeyboardMouseOutput::KeyboardMouseOutput(IWin32InputInjector* custom_injector)
    : injector_(custom_injector ? custom_injector : &defaultWin32Injector()) {}

KeyboardMouseOutput::~KeyboardMouseOutput() {
    releaseAllOwned();
}

void KeyboardMouseOutput::setKeyState(const std::string& key_code, bool pressed) {
    const auto vk = keyNameToVirtualKey(key_code);
    if (!vk) return;
    setKeyVkState(*vk, pressed);
}

void KeyboardMouseOutput::setKeyVkState(uint16_t vk, bool pressed) {
    std::scoped_lock lock(mutex_);
    if (pressed) {
        if (owned_keys_.contains(vk)) return;
        // Physical/virtual overlap protection: if user is already physically holding this key,
        // do not hijack ownership so OpenMapper will never spuriously release their physical press.
        if (injector_->isKeyPhysicallyDown(vk)) {
            return;
        }
        if (injector_->injectKey(vk, true)) {
            owned_keys_.insert(vk);
        } else {
            failed_injections_.fetch_add(1, std::memory_order_relaxed);
        }
    } else {
        // Strict ownership: only release keys that OpenMapper pressed.
        if (!owned_keys_.contains(vk)) return;
        if (injector_->injectKey(vk, false)) {
            owned_keys_.erase(vk);
        } else {
            failed_injections_.fetch_add(1, std::memory_order_relaxed);
            // Still remove from owned set if injection is blocked (e.g., UIPI) to avoid infinite retry storms,
            // while counting the failure in diagnostics.
            owned_keys_.erase(vk);
        }
    }
}

void KeyboardMouseOutput::setMouseButtonState(profile::MouseButtonId button, bool pressed) {
    const uint8_t key = static_cast<uint8_t>(button);
    std::scoped_lock lock(mutex_);
    if (pressed) {
        if (owned_mouse_buttons_.contains(key)) return;
        if (injector_->injectMouseButton(button, true)) {
            owned_mouse_buttons_.insert(key);
        } else {
            failed_injections_.fetch_add(1, std::memory_order_relaxed);
        }
    } else {
        if (!owned_mouse_buttons_.contains(key)) return;
        if (!injector_->injectMouseButton(button, false)) {
            failed_injections_.fetch_add(1, std::memory_order_relaxed);
        }
        owned_mouse_buttons_.erase(key);
    }
}

void KeyboardMouseOutput::moveMouseRelative(int32_t dx, int32_t dy) {
    if (dx == 0 && dy == 0) return;
    if (!injector_->injectMouseMove(dx, dy)) {
        failed_injections_.fetch_add(1, std::memory_order_relaxed);
    }
}

void KeyboardMouseOutput::releaseAllOwned() {
    std::scoped_lock lock(mutex_);
    for (uint16_t vk : owned_keys_) {
        if (!injector_->injectKey(vk, false)) {
            failed_injections_.fetch_add(1, std::memory_order_relaxed);
        }
    }
    owned_keys_.clear();

    for (uint8_t btn : owned_mouse_buttons_) {
        if (!injector_->injectMouseButton(static_cast<profile::MouseButtonId>(btn), false)) {
            failed_injections_.fetch_add(1, std::memory_order_relaxed);
        }
    }
    owned_mouse_buttons_.clear();
}

size_t KeyboardMouseOutput::ownedOutputCount() const noexcept {
    std::scoped_lock lock(mutex_);
    return owned_keys_.size() + owned_mouse_buttons_.size();
}

} // namespace openmapper::output
