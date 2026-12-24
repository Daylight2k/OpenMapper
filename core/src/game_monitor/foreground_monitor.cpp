#include "openmapper/game_monitor/foreground_monitor.hpp"
#include "openmapper/game_monitor/game_library.hpp"

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

#include <mutex>

namespace openmapper::game_monitor {

namespace {
std::mutex g_instance_mutex;
ForegroundMonitor* g_active_monitor = nullptr;
}

ForegroundMonitor::ForegroundMonitor(ForegroundCallback on_change)
    : on_change_(std::move(on_change)) {}

ForegroundMonitor::~ForegroundMonitor() {
    stop();
}

void ForegroundMonitor::start() {
    if (running_.exchange(true)) return;
    worker_ = std::thread([this]() { threadLoop(); });
}

void ForegroundMonitor::stop() {
    if (!running_.exchange(false)) return;
    if (thread_id_ != 0) {
        PostThreadMessageW(thread_id_, WM_QUIT, 0, 0);
    }
    if (worker_.joinable()) {
        worker_.join();
    }
}

void __stdcall ForegroundMonitor::winEventProc(
    void* /*hook*/,
    unsigned long event,
    void* hwnd,
    long /*id_object*/,
    long /*id_child*/,
    unsigned long /*event_thread*/,
    unsigned long /*event_time*/
) {
    if (event != EVENT_SYSTEM_FOREGROUND || !hwnd) return;
    std::scoped_lock lock(g_instance_mutex);
    if (g_active_monitor) {
        g_active_monitor->handleForegroundHwnd(hwnd);
    }
}

void ForegroundMonitor::handleForegroundHwnd(void* hwnd_ptr) {
    HWND hwnd = static_cast<HWND>(hwnd_ptr);
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == 0) return;

    HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!proc) return;

    char path_buf[MAX_PATH * 2]{};
    DWORD len = static_cast<DWORD>(sizeof(path_buf));
    const BOOL ok = QueryFullProcessImageNameA(proc, 0, path_buf, &len);
    CloseHandle(proc);

    if (!ok || len == 0) return;

    ForegroundWindowInfo info{};
    info.process_id = pid;
    info.executable_path = std::string(path_buf, len);
    info.executable_name = normalizeExeName(info.executable_path);

    if (on_change_) {
        on_change_(info);
    }
}

void ForegroundMonitor::threadLoop() {
    thread_id_ = GetCurrentThreadId();
    {
        std::scoped_lock lock(g_instance_mutex);
        g_active_monitor = this;
    }

    HWINEVENTHOOK hook = SetWinEventHook(
        EVENT_SYSTEM_FOREGROUND,
        EVENT_SYSTEM_FOREGROUND,
        nullptr,
        reinterpret_cast<WINEVENTPROC>(&ForegroundMonitor::winEventProc),
        0,
        0,
        WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS
    );

    MSG msg{};
    while (running_.load(std::memory_order_acquire) && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (hook) {
        UnhookWinEvent(hook);
    }
    {
        std::scoped_lock lock(g_instance_mutex);
        if (g_active_monitor == this) g_active_monitor = nullptr;
    }
}

} // namespace openmapper::game_monitor
