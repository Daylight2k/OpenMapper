#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <thread>

namespace openmapper::game_monitor {

struct ForegroundWindowInfo {
    uint32_t process_id = 0;
    std::string executable_path;
    std::string executable_name;
};

using ForegroundCallback = std::function<void(const ForegroundWindowInfo&)>;

// Event-driven Win32 foreground window monitor using SetWinEventHook(EVENT_SYSTEM_FOREGROUND).
class ForegroundMonitor {
public:
    explicit ForegroundMonitor(ForegroundCallback on_change);
    ~ForegroundMonitor();

    void start();
    void stop();

private:
    void threadLoop();
    void handleForegroundHwnd(void* hwnd);

    static void __stdcall winEventProc(
        void* hook,
        unsigned long event,
        void* hwnd,
        long id_object,
        long id_child,
        unsigned long event_thread,
        unsigned long event_time
    );

    ForegroundCallback on_change_;
    std::atomic<bool> running_{false};
    unsigned long thread_id_ = 0;
    std::thread worker_;
};

} // namespace openmapper::game_monitor
