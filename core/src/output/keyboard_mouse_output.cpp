#include "openmapper/output/keyboard_mouse_output.hpp"

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

#include <algorithm>
#include <cctype>
#include <string>

namespace openmapper::output {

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

KeyboardMouseOutput::~KeyboardMouseOutput() {
    releaseAllOwned();
}

void KeyboardMouseOutput::sendKeyVk(uint16_t vk, bool pressed) {
    INPUT input{};
    input.type = INPUT_KEYBOARD;
    input.ki.wVk = vk;
    input.ki.wScan = static_cast<WORD>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
    input.ki.dwFlags = pressed ? 0 : KEYEVENTF_KEYUP;
    SendInput(1, &input, sizeof(INPUT));
}

void KeyboardMouseOutput::sendMouseBtn(profile::MouseButtonId button, bool pressed) {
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
    SendInput(1, &input, sizeof(INPUT));
}

void KeyboardMouseOutput::setKeyState(const std::string& key_code, bool pressed) {
    const auto vk = keyNameToVirtualKey(key_code);
    if (!vk) return;

    std::scoped_lock lock(mutex_);
    if (pressed) {
        if (owned_keys_.insert(*vk).second) {
            sendKeyVk(*vk, true);
        }
    } else {
        // Strict ownership: only release keys that OpenMapper pressed.
        if (owned_keys_.erase(*vk) > 0) {
            sendKeyVk(*vk, false);
        }
    }
}

void KeyboardMouseOutput::setMouseButtonState(profile::MouseButtonId button, bool pressed) {
    const uint8_t key = static_cast<uint8_t>(button);
    std::scoped_lock lock(mutex_);
    if (pressed) {
        if (owned_mouse_buttons_.insert(key).second) {
            sendMouseBtn(button, true);
        }
    } else {
        if (owned_mouse_buttons_.erase(key) > 0) {
            sendMouseBtn(button, false);
        }
    }
}

void KeyboardMouseOutput::moveMouseRelative(int32_t dx, int32_t dy) {
    if (dx == 0 && dy == 0) return;
    INPUT input{};
    input.type = INPUT_MOUSE;
    input.mi.dx = dx;
    input.mi.dy = dy;
    input.mi.dwFlags = MOUSEEVENTF_MOVE;
    SendInput(1, &input, sizeof(INPUT));
}

void KeyboardMouseOutput::releaseAllOwned() {
    std::scoped_lock lock(mutex_);
    for (uint16_t vk : owned_keys_) {
        sendKeyVk(vk, false);
    }
    owned_keys_.clear();

    for (uint8_t btn : owned_mouse_buttons_) {
        sendMouseBtn(static_cast<profile::MouseButtonId>(btn), false);
    }
    owned_mouse_buttons_.clear();
}

size_t KeyboardMouseOutput::ownedOutputCount() const noexcept {
    std::scoped_lock lock(mutex_);
    return owned_keys_.size() + owned_mouse_buttons_.size();
}

} // namespace openmapper::output
