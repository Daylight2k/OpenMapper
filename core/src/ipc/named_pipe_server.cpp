#include "openmapper/ipc/named_pipe_server.hpp"

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

#include <spdlog/spdlog.h>

#include <chrono>
#include <cstdint>
#include <cstring>
#include <vector>

namespace openmapper::ipc {

namespace {
constexpr uint32_t kMaxFrameBytes = 1024 * 1024; // 1 MiB
}

NamedPipeServer::NamedPipeServer(CommandHandler handler, std::wstring pipe_name, std::wstring event_pipe_name)
    : handler_(std::move(handler)),
      pipe_name_(std::move(pipe_name)),
      event_pipe_name_(std::move(event_pipe_name)) {}

NamedPipeServer::~NamedPipeServer() {
    stop();
}

void NamedPipeServer::start() {
    if (running_.exchange(true)) return;
    rpc_worker_ = std::jthread([this](std::stop_token st) { rpcServerLoop(st); });
    event_worker_ = std::jthread([this](std::stop_token st) { eventServerLoop(st); });
}

void NamedPipeServer::stop() {
    if (!running_.exchange(false)) return;
    rpc_worker_.request_stop();
    event_worker_.request_stop();

    // Unblock ConnectNamedPipe on both pipes
    for (const auto* name : {pipe_name_.c_str(), event_pipe_name_.c_str()}) {
        HANDLE dummy = CreateFileW(name, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (dummy != INVALID_HANDLE_VALUE) CloseHandle(dummy);
    }
    if (rpc_worker_.joinable()) rpc_worker_.join();
    if (event_worker_.joinable()) event_worker_.join();
}

bool NamedPipeServer::writeFrame(void* pipe_handle, const std::string& utf8_json) {
    if (!pipe_handle || utf8_json.size() > kMaxFrameBytes) return false;
    HANDLE h = static_cast<HANDLE>(pipe_handle);
    const uint32_t len = static_cast<uint32_t>(utf8_json.size());

    std::vector<uint8_t> buf(4 + len);
    buf[0] = static_cast<uint8_t>(len & 0xFF);
    buf[1] = static_cast<uint8_t>((len >> 8) & 0xFF);
    buf[2] = static_cast<uint8_t>((len >> 16) & 0xFF);
    buf[3] = static_cast<uint8_t>((len >> 24) & 0xFF);
    std::memcpy(buf.data() + 4, utf8_json.data(), len);

    DWORD written = 0;
    BOOL ok = WriteFile(h, buf.data(), static_cast<DWORD>(buf.size()), &written, nullptr);
    return ok != FALSE && written == buf.size();
}

bool NamedPipeServer::readFrame(void* pipe_handle, std::string& out_json, std::stop_token st) {
    HANDLE h = static_cast<HANDLE>(pipe_handle);
    auto readExact = [&](uint8_t* dst, DWORD count) -> bool {
        DWORD total = 0;
        while (total < count && !st.stop_requested()) {
            DWORD avail = 0;
            if (!PeekNamedPipe(h, nullptr, 0, nullptr, &avail, nullptr)) {
                return false;
            }
            if (avail == 0) {
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
                continue;
            }
            DWORD got = 0;
            if (!ReadFile(h, dst + total, count - total, &got, nullptr) || got == 0) {
                return false;
            }
            total += got;
        }
        return total == count;
    };

    uint8_t hdr[4]{};
    if (!readExact(hdr, 4)) return false;

    const uint32_t len = static_cast<uint32_t>(hdr[0]) |
                         (static_cast<uint32_t>(hdr[1]) << 8) |
                         (static_cast<uint32_t>(hdr[2]) << 16) |
                         (static_cast<uint32_t>(hdr[3]) << 24);
    if (len == 0 || len > kMaxFrameBytes) return false;

    out_json.resize(len);
    return readExact(reinterpret_cast<uint8_t*>(out_json.data()), len);
}

void NamedPipeServer::emitEvent(const std::string& event_name, const nlohmann::json& payload) {
    std::scoped_lock lock(event_write_mutex_);
    if (!active_event_pipe_) return;

    nlohmann::json env = {
        {"protocol_version", kProtocolVersion},
        {"type", "event"},
        {"event", event_name},
        {"payload", payload}
    };
    if (!writeFrame(active_event_pipe_, env.dump())) {
        active_event_pipe_ = nullptr;
    }
}

void NamedPipeServer::eventServerLoop(std::stop_token st) {
    while (!st.stop_requested()) {
        HANDLE pipe = CreateNamedPipeW(
            event_pipe_name_.c_str(),
            PIPE_ACCESS_OUTBOUND,
            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
            1,
            64 * 1024,
            0,
            0,
            nullptr
        );
        if (pipe == INVALID_HANDLE_VALUE) {
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            continue;
        }

        BOOL connected = ConnectNamedPipe(pipe, nullptr)
            ? TRUE
            : (GetLastError() == ERROR_PIPE_CONNECTED);

        if (!connected || st.stop_requested()) {
            CloseHandle(pipe);
            continue;
        }

        spdlog::info("Event stream client connected.");
        {
            std::scoped_lock lock(event_write_mutex_);
            active_event_pipe_ = pipe;
        }

        // Wait until client disconnects or stop requested
        while (!st.stop_requested()) {
            {
                std::scoped_lock lock(event_write_mutex_);
                if (!active_event_pipe_) break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }

        {
            std::scoped_lock lock(event_write_mutex_);
            active_event_pipe_ = nullptr;
        }
        DisconnectNamedPipe(pipe);
        CloseHandle(pipe);
    }
}

void NamedPipeServer::rpcServerLoop(std::stop_token st) {
    while (!st.stop_requested()) {
        HANDLE pipe = CreateNamedPipeW(
            pipe_name_.c_str(),
            PIPE_ACCESS_DUPLEX,
            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
            1,
            64 * 1024,
            64 * 1024,
            0,
            nullptr
        );
        if (pipe == INVALID_HANDLE_VALUE) {
            spdlog::error("CreateNamedPipeW failed: {}", GetLastError());
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            continue;
        }

        BOOL connected = ConnectNamedPipe(pipe, nullptr)
            ? TRUE
            : (GetLastError() == ERROR_PIPE_CONNECTED);

        if (!connected || st.stop_requested()) {
            CloseHandle(pipe);
            continue;
        }

        spdlog::info("RPC client connected to Named Pipe.");

        std::string raw_req;
        while (!st.stop_requested() && readFrame(pipe, raw_req, st)) {
            nlohmann::json resp = {
                {"protocol_version", kProtocolVersion},
                {"type", "response"},
                {"id", ""},
                {"ok", false},
                {"payload", nlohmann::json::object()},
                {"error", nullptr}
            };

            try {
                auto req = nlohmann::json::parse(raw_req);
                resp["id"] = req.value("id", std::string());
                const int ver = req.value("protocol_version", 0);
                if (ver != kProtocolVersion) {
                    resp["error"] = "Unsupported protocol_version (expected 1).";
                } else {
                    const std::string cmd = req.value("command", std::string());
                    const auto payload = req.contains("payload") ? req["payload"] : nlohmann::json::object();
                    auto result_payload = handler_(cmd, payload);
                    if (result_payload.contains("__error")) {
                        resp["ok"] = false;
                        resp["error"] = result_payload["__error"];
                    } else {
                        resp["ok"] = true;
                        resp["payload"] = std::move(result_payload);
                    }
                }
            } catch (const std::exception& ex) {
                resp["ok"] = false;
                resp["error"] = std::string("IPC request error: ") + ex.what();
            }

            if (!writeFrame(pipe, resp.dump())) {
                break;
            }
        }

        FlushFileBuffers(pipe);
        DisconnectNamedPipe(pipe);
        CloseHandle(pipe);
        spdlog::info("RPC client disconnected.");
    }
}

} // namespace openmapper::ipc
