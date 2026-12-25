#include "openmapper/macro_engine/macro_runner.hpp"
#include "openmapper/output/keyboard_mouse_output.hpp"

#include <algorithm>
#include <chrono>

namespace openmapper::macro_engine {

namespace {
constexpr size_t kMaxQueuedMacros = 8;

profile::MouseButtonId parseMouseButton(std::string_view name) noexcept {
    if (name == "Right") return profile::MouseButtonId::Right;
    if (name == "Middle") return profile::MouseButtonId::Middle;
    if (name == "X1") return profile::MouseButtonId::X1;
    if (name == "X2") return profile::MouseButtonId::X2;
    return profile::MouseButtonId::Left;
}
} // namespace

MacroRunner::MacroRunner(output::IOutputSink& output) : output_(output) {}

MacroRunner::~MacroRunner() {
    stop();
}

void MacroRunner::start() {
    if (running_.exchange(true)) return;
    worker_ = std::jthread([this](std::stop_token st) { workerLoop(st); });
}

void MacroRunner::stop() {
    if (!running_.exchange(false)) return;
    cancelAll();
    worker_.request_stop();
    cv_.notify_all();
    if (worker_.joinable()) {
        worker_.join();
    }
}

void MacroRunner::enqueue(std::vector<profile::MacroStep> steps) {
    if (steps.empty()) return;
    {
        std::scoped_lock lock(mutex_);
        if (queue_.size() >= kMaxQueuedMacros) return;
        queue_.push_back(std::move(steps));
    }
    cv_.notify_one();
}

void MacroRunner::cancelAll() {
    cancel_generation_.fetch_add(1, std::memory_order_acq_rel);
    {
        std::scoped_lock lock(mutex_);
        queue_.clear();
    }
    clearHeldKeys();
    cv_.notify_all();
}

bool MacroRunner::isKeyHeld(uint16_t vk) const noexcept {
    if (vk == 0 || vk >= held_vks_.size()) return false;
    return held_vks_[vk].load(std::memory_order_acquire) > 0;
}

void MacroRunner::clearHeldKeys() noexcept {
    for (auto& slot : held_vks_) {
        slot.store(0, std::memory_order_release);
    }
}

void MacroRunner::workerLoop(std::stop_token st) {
    while (!st.stop_requested()) {
        std::vector<profile::MacroStep> next;
        uint64_t gen = 0;
        {
            std::unique_lock lock(mutex_);
            cv_.wait(lock, [&]() { return st.stop_requested() || !queue_.empty(); });
            if (st.stop_requested()) break;
            next = std::move(queue_.front());
            queue_.pop_front();
            gen = cancel_generation_.load(std::memory_order_acquire);
        }
        executeSequence(next, gen, st);
    }
}

void MacroRunner::executeSequence(const std::vector<profile::MacroStep>& steps, uint64_t generation, std::stop_token st) {
    for (const auto& step : steps) {
        if (st.stop_requested() || cancel_generation_.load(std::memory_order_acquire) != generation) {
            return;
        }
        if (step.delay_ms > 0) {
            const uint32_t clamped_ms = std::min(step.delay_ms, 5000u);
            std::unique_lock lock(mutex_);
            cv_.wait_for(lock, std::chrono::milliseconds(clamped_ms), [&]() {
                return st.stop_requested() || cancel_generation_.load(std::memory_order_acquire) != generation;
            });
            if (st.stop_requested() || cancel_generation_.load(std::memory_order_acquire) != generation) {
                return;
            }
        }

        switch (step.type) {
            case profile::MacroStepType::KeyDown:
                if (auto vk = output::keyNameToVirtualKey(step.code); vk && *vk < held_vks_.size()) {
                    held_vks_[*vk].fetch_add(1, std::memory_order_acq_rel);
                }
                output_.setKeyState(step.code, true);
                break;
            case profile::MacroStepType::KeyUp:
                if (auto vk = output::keyNameToVirtualKey(step.code); vk && *vk < held_vks_.size()) {
                    uint8_t cur = held_vks_[*vk].load(std::memory_order_acquire);
                    while (cur > 0 && !held_vks_[*vk].compare_exchange_weak(cur, static_cast<uint8_t>(cur - 1), std::memory_order_acq_rel)) {
                    }
                }
                output_.setKeyState(step.code, false);
                break;
            case profile::MacroStepType::MouseDown:
                output_.setMouseButtonState(parseMouseButton(step.code), true);
                break;
            case profile::MacroStepType::MouseUp:
                output_.setMouseButtonState(parseMouseButton(step.code), false);
                break;
            case profile::MacroStepType::Delay:
                break;
        }
    }
}

} // namespace openmapper::macro_engine
