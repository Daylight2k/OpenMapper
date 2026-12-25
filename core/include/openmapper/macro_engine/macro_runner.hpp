#pragma once

#include "openmapper/output/output_sink.hpp"
#include "openmapper/profile/profile.hpp"

#include <array>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

namespace openmapper::macro_engine {

// Asynchronous bounded macro executor. Never blocks the input hot loop; cancels cleanly on stop.
class MacroRunner {
public:
    explicit MacroRunner(output::IOutputSink& output);
    ~MacroRunner();

    void start();
    void stop();

    // Non-blocking enqueue from the mapping hot loop. Drops if queue is full.
    void enqueue(std::vector<profile::MacroStep> steps);

    // Cancels pending macros and interrupts any in-flight delay immediately.
    void cancelAll();

    // Lock-free check used by MappingEngine so normal button release does not cut off an active macro key.
    [[nodiscard]] bool isKeyHeld(uint16_t vk) const noexcept;

private:
    void workerLoop(std::stop_token st);
    void executeSequence(const std::vector<profile::MacroStep>& steps, uint64_t generation, std::stop_token st);
    void clearHeldKeys() noexcept;

    output::IOutputSink& output_;
    std::mutex mutex_;
    std::condition_variable cv_;
    std::deque<std::vector<profile::MacroStep>> queue_;
    std::array<std::atomic<uint8_t>, 256> held_vks_{};
    std::atomic<uint64_t> cancel_generation_{0};
    std::atomic<bool> running_{false};
    std::jthread worker_;
};

} // namespace openmapper::macro_engine
