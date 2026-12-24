#include <gtest/gtest.h>

#include "openmapper/diagnostics/metrics_collector.hpp"
#include "openmapper/output/keyboard_mouse_output.hpp"
#include "openmapper/remap/mapping_engine.hpp"

#include <atomic>
#include <chrono>
#include <iostream>
#include <thread>
#include <unordered_set>
#include <vector>

using namespace openmapper;
using namespace openmapper::output;
using namespace openmapper::profile;
using namespace openmapper::remap;

namespace {

class FakeWin32Injector final : public IWin32InputInjector {
public:
    bool fail_next_inject = false;
    std::unordered_set<uint16_t> physically_held_vks;
    std::vector<std::pair<uint16_t, bool>> key_events;
    std::vector<std::pair<MouseButtonId, bool>> mouse_events;

    bool injectKey(uint16_t vk, bool pressed) noexcept override {
        if (fail_next_inject) return false;
        key_events.emplace_back(vk, pressed);
        return true;
    }

    bool injectMouseButton(MouseButtonId button, bool pressed) noexcept override {
        if (fail_next_inject) return false;
        mouse_events.emplace_back(button, pressed);
        return true;
    }

    bool injectMouseMove(int32_t, int32_t) noexcept override {
        return !fail_next_inject;
    }

    bool isKeyPhysicallyDown(uint16_t vk) const noexcept override {
        return physically_held_vks.contains(vk);
    }
};

} // namespace

TEST(M1ReliabilityTest, SendInputFailureDoesNotCorruptOwnership) {
    FakeWin32Injector injector;
    injector.fail_next_inject = true;

    KeyboardMouseOutput out(&injector);
    out.setKeyState("Space", true);
    out.setMouseButtonState(MouseButtonId::Left, true);

    EXPECT_EQ(out.ownedOutputCount(), 0u);
    EXPECT_EQ(out.failedInjectionCount(), 2u);
    EXPECT_TRUE(injector.key_events.empty());
    EXPECT_TRUE(injector.mouse_events.empty());
}

TEST(M1ReliabilityTest, PhysicalKeyOverlapDoesNotHijackOrSpuriouslyRelease) {
    FakeWin32Injector injector;
    const auto space_vk = keyNameToVirtualKey("Space").value();
    injector.physically_held_vks.insert(space_vk);

    KeyboardMouseOutput out(&injector);
    // Controller tries to press & release Space while user is physically holding Space
    out.setKeyState("Space", true);
    EXPECT_EQ(out.ownedOutputCount(), 0u);
    EXPECT_TRUE(injector.key_events.empty());

    out.setKeyState("Space", false);
    out.releaseAllOwned();
    // OpenMapper must NEVER inject a key-up for a key held physically by the user
    EXPECT_TRUE(injector.key_events.empty());
}

TEST(M1ReliabilityTest, DisconnectReconnect1000CyclesZeroStuckOutputs) {
    FakeWin32Injector injector;
    KeyboardMouseOutput out(&injector);
    MappingEngine engine(out);
    ASSERT_TRUE(engine.applyProfile(createDefaultDesktopProfile()).hasValue());

    ControllerState held{};
    held.buttons = toMask(ButtonId::BtnSouth) | toMask(ButtonId::BtnEast) |
                   toMask(ButtonId::BtnRb) | toMask(ButtonId::BtnLb);

    for (int i = 0; i < 1000; ++i) {
        held.timestamp_ns = static_cast<uint64_t>(i) * 1'000'000ULL;
        engine.processFrame(held);
        EXPECT_GT(out.ownedOutputCount(), 0u);

        // Simulate abrupt physical controller unplug while buttons are held
        engine.onDeviceDisconnected();
        ASSERT_EQ(out.ownedOutputCount(), 0u) << "Stuck output detected on cycle " << i;
    }
}

TEST(M1ReliabilityTest, ConcurrentHotReloadAndHotLoopThreadSafety) {
    FakeWin32Injector injector;
    KeyboardMouseOutput out(&injector);
    MappingEngine engine(out);
    ASSERT_TRUE(engine.applyProfile(createDefaultDesktopProfile()).hasValue());

    std::atomic<bool> stop{false};
    std::thread hot_loop([&]() {
        ControllerState frame{};
        uint64_t tick = 0;
        while (!stop.load(std::memory_order_acquire)) {
            frame.buttons = (tick % 2 == 0) ? toMask(ButtonId::BtnSouth) : toMask(ButtonId::BtnRb);
            frame.right_stick = {0.5f, -0.3f};
            frame.timestamp_ns = (++tick) * 1'000'000ULL;
            engine.processFrame(frame);
        }
    });

    for (int i = 0; i < 300; ++i) {
        Profile p = createDefaultDesktopProfile();
        p.id = (i % 2 == 0) ? "profile-a" : "profile-b";
        ASSERT_TRUE(engine.applyProfile(std::move(p)).hasValue());
    }

    stop.store(true, std::memory_order_release);
    hot_loop.join();

    engine.emergencyStop();
    EXPECT_EQ(out.ownedOutputCount(), 0u);
}

TEST(M1ReliabilityTest, HotLoopLatencyBenchmark100kFrames) {
    FakeWin32Injector injector;
    KeyboardMouseOutput out(&injector);
    MappingEngine engine(out);
    ASSERT_TRUE(engine.applyProfile(createDefaultDesktopProfile()).hasValue());

    diagnostics::MetricsCollector metrics;
    ControllerState frame{};
    frame.right_stick = {0.42f, -0.25f};

    using clock = std::chrono::steady_clock;
    constexpr int kIterations = 100'000;

    for (int i = 0; i < kIterations; ++i) {
        frame.buttons = (i & 1) ? (toMask(ButtonId::BtnSouth) | toMask(ButtonId::BtnRb)) : 0;
        const auto t0 = clock::now();
        frame.timestamp_ns = static_cast<uint64_t>(i) * 1'000'000ULL;
        engine.processFrame(frame);
        const auto t1 = clock::now();
        const double us = std::chrono::duration<double, std::micro>(t1 - t0).count();
        metrics.recordCycle(us, static_cast<uint64_t>(i) * 1'000'000ULL, us > 5000.0);
    }

    const auto snap = metrics.snapshot();
    std::cout << "[M1 Benchmark 100k frames] avg=" << snap.avg_processing_us
              << " us, P95=" << snap.p95_processing_us
              << " us, P99=" << snap.p99_processing_us
              << " us, max=" << snap.max_processing_us << " us\n";

    // Target from OPENMAPPER_DEVELOPMENT_ROADMAP.md §6: P95 < 5 ms (5000 us)
    EXPECT_LT(snap.p95_processing_us, 5000.0);
    engine.emergencyStop();
    EXPECT_EQ(out.ownedOutputCount(), 0u);
}
