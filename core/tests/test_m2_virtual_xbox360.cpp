#include <gtest/gtest.h>

#include "openmapper/hidhide/hidhide_manager.hpp"
#include "openmapper/output/keyboard_mouse_output.hpp"
#include "openmapper/remap/mapping_engine.hpp"
#include "openmapper/virtual_device/vigem_virtual_backend.hpp"
#include "openmapper/virtual_device/virtual_device_manager.hpp"
#include "openmapper/virtual_device/xbox360_report.hpp"

#include <filesystem>
#include <vector>

using namespace openmapper;
using namespace openmapper::profile;
using namespace openmapper::remap;
using namespace openmapper::virtual_device;

namespace {

class MockVirtualXbox360Backend final : public IVirtualControllerBackend {
public:
    std::string_view name() const noexcept override { return "MockVirtualXbox360"; }
    bool isAvailable() const noexcept override { return available; }
    bool isConnected() const noexcept override { return connected; }
    std::string statusMessage() const override { return "Mock virtual Xbox 360 ready"; }

    Result<void> connect() override {
        if (!available) return Result<void>::err("UNAVAILABLE", "Mock unavailable");
        connected = true;
        connect_calls++;
        return Result<void>::ok();
    }

    void disconnect() override {
        connected = false;
        disconnect_calls++;
    }

    Result<void> submitReport(const VirtualControllerState& state) override {
        if (!connected) return Result<void>::err("NOT_CONNECTED", "Not connected");
        last_state = state;
        last_report = translateToXbox360Report(state);
        reports.push_back(last_report);
        return Result<void>::ok();
    }

    void setRumbleCallback(RumbleCallback cb) override {
        rumble_cb = std::move(cb);
    }

    void simulateGameRumble(float left, float right) {
        if (rumble_cb) rumble_cb(left, right);
    }

    bool available = true;
    bool connected = false;
    int connect_calls = 0;
    int disconnect_calls = 0;
    VirtualControllerState last_state{};
    Xbox360Report last_report{};
    std::vector<Xbox360Report> reports;
    RumbleCallback rumble_cb;
};

class DummySink final : public output::IOutputSink {
public:
    void setKeyState(const std::string&, bool) override {}
    void setMouseButtonState(MouseButtonId, bool) override {}
    void moveMouseRelative(int32_t, int32_t) override {}
    void releaseAllOwned() override {}
    size_t ownedOutputCount() const noexcept override { return 0; }
};

} // namespace

TEST(M2VirtualXbox360Test, TranslatesButtonsSticksTriggersAndClamps) {
    VirtualControllerState st{};
    st.buttons = toMask(ButtonId::BtnSouth) | toMask(ButtonId::BtnLb) |
                 toMask(ButtonId::DpadUp) | toMask(ButtonId::BtnGuide);
    st.left_stick = {1.5f, -1.5f};   // Out-of-range must clamp cleanly
    st.right_stick = {-0.5f, 0.5f};
    st.left_trigger = 1.0f;
    st.right_trigger = 0.5f;

    const auto r = translateToXbox360Report(st);
    EXPECT_EQ(r.buttons, x360_bits::kA | x360_bits::kLeftShoulder | x360_bits::kDpadUp | x360_bits::kGuide);
    EXPECT_EQ(r.thumb_lx, 32767);
    EXPECT_EQ(r.thumb_ly, -32768);
    EXPECT_NEAR(r.thumb_rx, -16384, 2);
    EXPECT_NEAR(r.thumb_ry, 16384, 2);
    EXPECT_EQ(r.left_trigger, 255);
    EXPECT_NEAR(r.right_trigger, 128, 1);
}

TEST(M2VirtualXbox360Test, LifecycleDisconnectResetsNeutralAndForwardsRumble) {
    auto backend = std::make_unique<MockVirtualXbox360Backend>();
    auto* raw_backend = backend.get();
    VirtualDeviceManager mgr(std::move(backend));

    float forwarded_left = 0.0f;
    float forwarded_right = 0.0f;
    mgr.setRumbleForwardCallback([&](float l, float r) {
        forwarded_left = l;
        forwarded_right = r;
    });

    ASSERT_TRUE(mgr.ensureConnected().hasValue());
    EXPECT_TRUE(mgr.isConnected());

    VirtualControllerState active{};
    active.buttons = toMask(ButtonId::BtnSouth);
    active.left_stick = {1.0f, 0.0f};
    ASSERT_TRUE(mgr.submitState(active).hasValue());
    EXPECT_EQ(raw_backend->last_report.buttons, x360_bits::kA);

    // Rumble from game -> forwarded to physical controller callback
    raw_backend->simulateGameRumble(0.8f, 0.4f);
    EXPECT_FLOAT_EQ(forwarded_left, 0.8f);
    EXPECT_FLOAT_EQ(forwarded_right, 0.4f);
    EXPECT_EQ(mgr.diagnostics().rumble_events_forwarded, 1u);

    // Safe disconnect must submit neutral report before disconnecting
    mgr.disconnectSafe();
    EXPECT_FALSE(mgr.isConnected());
    EXPECT_EQ(raw_backend->last_report, neutralXbox360Report());
}

TEST(M2VirtualXbox360Test, MappingEngineRoutesVirtualButtonsSticksAndResetsOnDisconnect) {
    auto backend = std::make_unique<MockVirtualXbox360Backend>();
    auto* raw_backend = backend.get();
    VirtualDeviceManager vdm(std::move(backend));
    ASSERT_TRUE(vdm.ensureConnected().hasValue());

    DummySink kb_sink;
    MappingEngine engine(kb_sink, &vdm);

    Profile p{};
    p.schema_version = kCurrentSchemaVersion;
    p.id = "xbox360-virtual";
    p.name = "Virtual Xbox 360";
    p.output_mode = OutputMode::VirtualController;
    p.virtual_type = VirtualControllerType::Xbox360;
    p.default_layer_id = "main";

    Layer l{};
    l.id = "main";
    l.name = "Main";
    l.left_stick.output_mode = StickOutputMode::VirtualStick;
    l.left_stick.config.inner_deadzone = 0.05f;
    // Remap physical East (B/Circle) -> Virtual South (A)
    l.mappings.push_back(ButtonMapping{
        ButtonId::BtnEast,
        {ActivatorConfig{ActivatorType::SinglePress, 300, 300, 80,
            Action{ActionType::VirtualButton, "", MouseButtonId::Left, ButtonId::BtnSouth}}}
    });
    p.layers.push_back(std::move(l));

    ASSERT_TRUE(engine.applyProfile(std::move(p)).hasValue());

    ControllerState in{};
    in.buttons = toMask(ButtonId::BtnEast);
    in.left_stick = {0.75f, 0.0f};
    in.right_trigger = 1.0f;
    in.timestamp_ns = 1'000'000;

    engine.processFrame(in);
    EXPECT_EQ(raw_backend->last_report.buttons, x360_bits::kA);
    EXPECT_GT(raw_backend->last_report.thumb_lx, 20000);
    EXPECT_EQ(raw_backend->last_report.right_trigger, 255);

    // Physical controller disconnect must immediately neutralize virtual Xbox 360
    engine.onDeviceDisconnected();
    EXPECT_EQ(raw_backend->last_report, neutralXbox360Report());
}

TEST(M2VirtualXbox360Test, HidHideRefusesToHideWithoutActiveVirtualOutput) {
    const auto tmp = std::filesystem::temp_directory_path() / "openmapper_test_hidden.json";
    std::error_code ec;
    std::filesystem::remove(tmp, ec);

    hidhide::HidHideManager hh(tmp);
    auto res = hh.hideDevice("HID\\VID_054C&PID_0CE6\\TEST", false);
    EXPECT_FALSE(res.hasValue());
    EXPECT_EQ(res.error().code, "VIRTUAL_OUTPUT_REQUIRED");

    std::filesystem::remove(tmp, ec);
}

TEST(M2VirtualXbox360Test, HidHideControlsDriverBlacklistWhitelistAndPreservesUserRules) {
    class MockHidHideDriver final : public hidhide::IHidHideDriverClient {
    public:
        bool isDriverPresent() const noexcept override { return true; }
        Result<std::vector<std::wstring>> getWhitelist() const override { return Result<std::vector<std::wstring>>::ok(whitelist); }
        Result<void> setWhitelist(const std::vector<std::wstring>& entries) override {
            whitelist = entries;
            return Result<void>::ok();
        }
        Result<std::vector<std::wstring>> getBlacklist() const override { return Result<std::vector<std::wstring>>::ok(blacklist); }
        Result<void> setBlacklist(const std::vector<std::wstring>& entries) override {
            blacklist = entries;
            return Result<void>::ok();
        }
        Result<bool> getActive() const override { return Result<bool>::ok(active); }
        Result<void> setActive(bool a) override {
            active = a;
            return Result<void>::ok();
        }
        Result<std::wstring> currentProcessNtPath() const override {
            return Result<std::wstring>::ok(L"\\Device\\HarddiskVolume3\\OpenMapper\\openmapper-core.exe");
        }

        std::vector<std::wstring> whitelist;
        std::vector<std::wstring> blacklist{L"HID\\VID_1111&PID_2222\\USER_OWNED_RULE"};
        bool active = false;
    };

    const auto tmp = std::filesystem::temp_directory_path() / "openmapper_test_hidhide_ioctl.json";
    std::error_code ec;
    std::filesystem::remove(tmp, ec);

    auto mock = std::make_unique<MockHidHideDriver>();
    auto* raw_mock = mock.get();
    hidhide::HidHideManager hh(tmp, std::move(mock));

    // Hide physical device with virtual output active
    ASSERT_TRUE(hh.hideDevice("HID\\VID_054C&PID_0CE6\\OPENMAPPER_DEV", true).hasValue());
    EXPECT_TRUE(raw_mock->active);
    EXPECT_EQ(raw_mock->whitelist.size(), 1u);
    EXPECT_EQ(raw_mock->blacklist.size(), 2u); // User rule + OpenMapper device

    // Recover all owned -> removes ONLY OpenMapper device, preserves USER_OWNED_RULE!
    EXPECT_EQ(hh.recoverAllOwned(), 1u);
    ASSERT_EQ(raw_mock->blacklist.size(), 1u);
    EXPECT_EQ(raw_mock->blacklist[0], L"HID\\VID_1111&PID_2222\\USER_OWNED_RULE");

    std::filesystem::remove(tmp, ec);
}

TEST(M2VirtualXbox360Test, DefaultVigemBackendReportsGracefulStatusWithoutCrashing) {
    auto backend = createDefaultVirtualControllerBackend();
    ASSERT_NE(backend, nullptr);
    EXPECT_FALSE(backend->name().empty());
    EXPECT_FALSE(backend->statusMessage().empty());

    // If ViGEmBus is not installed on this test host, connect() must fail cleanly without crashing.
    if (!backend->isAvailable()) {
        auto res = backend->connect();
        EXPECT_FALSE(res.hasValue());
        EXPECT_FALSE(backend->isConnected());
    }
}

TEST(M2VirtualXbox360Test, HidHideRecoverPreservesManifestWhenDriverWriteFails) {
    class FailingRecoverDriver final : public hidhide::IHidHideDriverClient {
    public:
        bool isDriverPresent() const noexcept override { return true; }
        Result<std::vector<std::wstring>> getWhitelist() const override { return Result<std::vector<std::wstring>>::ok(whitelist); }
        Result<void> setWhitelist(const std::vector<std::wstring>& entries) override {
            whitelist = entries;
            return Result<void>::ok();
        }
        Result<std::vector<std::wstring>> getBlacklist() const override { return Result<std::vector<std::wstring>>::ok(blacklist); }
        Result<void> setBlacklist(const std::vector<std::wstring>& entries) override {
            if (fail_next_set_blacklist) {
                return Result<void>::err("IOCTL_FAILED", "Simulated driver write failure");
            }
            blacklist = entries;
            return Result<void>::ok();
        }
        Result<bool> getActive() const override { return Result<bool>::ok(active); }
        Result<void> setActive(bool a) override { active = a; return Result<void>::ok(); }
        Result<std::wstring> currentProcessNtPath() const override {
            return Result<std::wstring>::ok(L"\\Device\\HarddiskVolume3\\OpenMapper\\openmapper-core.exe");
        }

        std::vector<std::wstring> whitelist;
        std::vector<std::wstring> blacklist;
        bool active = false;
        bool fail_next_set_blacklist = false;
    };

    const auto tmp = std::filesystem::temp_directory_path() / "openmapper_test_hidhide_fail_recover.json";
    std::error_code ec;
    std::filesystem::remove(tmp, ec);

    auto mock = std::make_unique<FailingRecoverDriver>();
    auto* raw = mock.get();
    hidhide::HidHideManager hh(tmp, std::move(mock));

    ASSERT_TRUE(hh.hideDevice("HID\\VID_054C&PID_0CE6\\KEEP_ME", true).hasValue());
    ASSERT_EQ(hh.status().owned_hidden_devices.size(), 1u);

    // Simulate driver IOCTL failure during recovery -> manifest MUST NOT be wiped!
    raw->fail_next_set_blacklist = true;
    EXPECT_EQ(hh.recoverAllOwned(), 0u);
    EXPECT_EQ(hh.status().owned_hidden_devices.size(), 1u);

    // Subsequent retry succeeds -> now manifest is cleanly cleared!
    raw->fail_next_set_blacklist = false;
    EXPECT_EQ(hh.recoverAllOwned(), 1u);
    EXPECT_TRUE(hh.status().owned_hidden_devices.empty());
    EXPECT_TRUE(raw->blacklist.empty());

    std::filesystem::remove(tmp, ec);
}

TEST(M2VirtualXbox360Test, HidHideRecoverPreservesManifestWhenDriverIsInaccessible) {
    class InaccessibleDriver final : public hidhide::IHidHideDriverClient {
    public:
        bool isDriverPresent() const noexcept override { return presence == hidhide::DriverPresence::Present; }
        hidhide::DriverPresence driverPresence() const noexcept override { return presence; }
        Result<std::vector<std::wstring>> getWhitelist() const override { return Result<std::vector<std::wstring>>::ok(wl); }
        Result<void> setWhitelist(const std::vector<std::wstring>& e) override { wl = e; return Result<void>::ok(); }
        Result<std::vector<std::wstring>> getBlacklist() const override { return Result<std::vector<std::wstring>>::ok(bl); }
        Result<void> setBlacklist(const std::vector<std::wstring>& e) override { bl = e; return Result<void>::ok(); }
        Result<bool> getActive() const override { return Result<bool>::ok(active); }
        Result<void> setActive(bool a) override { active = a; return Result<void>::ok(); }
        Result<std::wstring> currentProcessNtPath() const override {
            return Result<std::wstring>::ok(L"\\Device\\HarddiskVolume3\\OpenMapper\\openmapper-core.exe");
        }

        hidhide::DriverPresence presence = hidhide::DriverPresence::Present;
        std::vector<std::wstring> wl;
        std::vector<std::wstring> bl;
        bool active = false;
    };

    const auto tmp = std::filesystem::temp_directory_path() / "openmapper_test_hidhide_inaccessible.json";
    std::error_code ec;
    std::filesystem::remove(tmp, ec);

    auto mock = std::make_unique<InaccessibleDriver>();
    auto* raw = mock.get();
    hidhide::HidHideManager hh(tmp, std::move(mock));

    ASSERT_TRUE(hh.hideDevice("HID\\VID_054C&PID_0CE6\\INACCESSIBLE_TEST", true).hasValue());

    // Driver becomes transiently inaccessible (e.g. ERROR_ACCESS_DENIED) -> MUST NOT wipe manifest!
    raw->presence = hidhide::DriverPresence::Inaccessible;
    EXPECT_EQ(hh.recoverAllOwned(), 0u);
    EXPECT_EQ(hh.status().owned_hidden_devices.size(), 1u);

    std::filesystem::remove(tmp, ec);
}
