#pragma once

#include <atomic>
#include <functional>
#include <mutex>
#include <nlohmann/json.hpp>
#include <string>
#include <thread>

namespace openmapper::ipc {

constexpr int kProtocolVersion = 1;
constexpr const wchar_t* kDefaultPipeName = L"\\\\.\\pipe\\openmapper_ipc_v1";
constexpr const wchar_t* kDefaultEventPipeName = L"\\\\.\\pipe\\openmapper_events_v1";

using CommandHandler = std::function<nlohmann::json(const std::string& command, const nlohmann::json& payload)>;

// Windows Named Pipe IPC server with separate RPC pipe and Event Stream pipe (4-byte LE length-prefixed JSON).
class NamedPipeServer {
public:
    explicit NamedPipeServer(
        CommandHandler handler,
        std::wstring pipe_name = kDefaultPipeName,
        std::wstring event_pipe_name = kDefaultEventPipeName
    );
    ~NamedPipeServer();

    void start();
    void stop();

    // Thread-safe event broadcast to the connected event-stream client (non-blocking drop if no client).
    void emitEvent(const std::string& event_name, const nlohmann::json& payload);

private:
    void rpcServerLoop(std::stop_token st);
    void eventServerLoop(std::stop_token st);
    bool writeFrame(void* pipe_handle, const std::string& utf8_json);
    bool readFrame(void* pipe_handle, std::string& out_json, std::stop_token st);

    CommandHandler handler_;
    std::wstring pipe_name_;
    std::wstring event_pipe_name_;
    std::jthread rpc_worker_;
    std::jthread event_worker_;
    std::mutex event_write_mutex_;
    void* active_event_pipe_ = nullptr; // HANDLE
    std::atomic<bool> running_{false};
};

} // namespace openmapper::ipc
