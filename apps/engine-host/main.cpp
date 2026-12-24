#include "openmapper/engine/core_engine.hpp"
#include "openmapper/input/hid_adapter.hpp"
#include "openmapper/input/xinput_adapter.hpp"

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <ShlObj.h>

#include <spdlog/spdlog.h>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <thread>

namespace {

std::atomic<bool> g_shutdown_requested{false};

BOOL WINAPI consoleCtrlHandler(DWORD ctrl_type) {
    if (ctrl_type == CTRL_C_EVENT || ctrl_type == CTRL_BREAK_EVENT || ctrl_type == CTRL_CLOSE_EVENT) {
        g_shutdown_requested.store(true, std::memory_order_release);
        return TRUE;
    }
    return FALSE;
}

std::filesystem::path defaultProfileDir() {
    // Use Win32 Known Folder (C:\Users\<User>\AppData\Roaming\OpenMapper\profiles)
    // so Unicode usernames work reliably and data persists across app updates.
    PWSTR roaming = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &roaming)) && roaming) {
        std::filesystem::path base(roaming);
        CoTaskMemFree(roaming);
        return base / "OpenMapper" / "profiles";
    }
    if (const char* appdata = std::getenv("APPDATA")) {
        return std::filesystem::path(appdata) / "OpenMapper" / "profiles";
    }
    return std::filesystem::current_path() / "profiles";
}

int runCliHardwareTest() {
    openmapper::device::DeviceManager dm;
    dm.registerAdapter(std::make_unique<openmapper::input::XInputAdapter>());
    dm.registerAdapter(std::make_unique<openmapper::input::HidAdapter>());
    dm.refreshDevices();

    const auto devices = dm.getConnectedDevices();
    std::cout << "OpenMapper 2.0 CLI Hardware Test\n";
    std::cout << "Detected physical controllers: " << devices.size() << "\n";
    for (const auto& d : devices) {
        std::cout << "  - [" << d.id << "] " << d.name
                  << " (" << openmapper::toString(d.family) << ", "
                  << openmapper::toString(d.connection_mode) << ", backend=" << d.backend << ")\n";
    }
    if (devices.empty()) {
        std::cout << "No physical controllers detected. Connect an Xbox or DualSense/DS4 controller and retry.\n";
        return 0;
    }

    std::cout << "Polling primary controller for 5 seconds (Ctrl+C to stop)...\n";
    const auto end_time = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!g_shutdown_requested.load() && std::chrono::steady_clock::now() < end_time) {
        if (auto st = dm.pollDevice(devices.front().id)) {
            std::cout << "\rButtons=0x" << std::hex << st->buttons << std::dec
                      << " LS=(" << st->left_stick.x << "," << st->left_stick.y << ")"
                      << " RS=(" << st->right_stick.x << "," << st->right_stick.y << ")"
                      << " LT=" << st->left_trigger << " RT=" << st->right_trigger << "    " << std::flush;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    std::cout << "\nCLI hardware test complete.\n";
    return 0;
}

} // namespace

int main(int argc, char* argv[]) {
    SetConsoleCtrlHandler(consoleCtrlHandler, TRUE);

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--cli-test") {
            return runCliHardwareTest();
        }
    }

    spdlog::set_level(spdlog::level::info);
    spdlog::info("OpenMapper 2.0 Core Engine Host starting (PID={})", GetCurrentProcessId());

    openmapper::engine::CoreEngine engine(defaultProfileDir(), []() {
        g_shutdown_requested.store(true, std::memory_order_release);
    });
    engine.start();

    while (!g_shutdown_requested.load(std::memory_order_acquire)) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    engine.stop();
    spdlog::info("OpenMapper 2.0 Core Engine exited cleanly.");
    return 0;
}
