#pragma once

#include "openmapper/domain/types.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <mutex>

namespace openmapper::diagnostics {

class MetricsCollector {
public:
    static constexpr size_t kWindowSize = 1024;

    // Hot-loop safe: zero heap allocations, fixed ring buffer.
    void recordCycle(double processing_us, uint64_t now_ns, bool missed = false) noexcept {
        std::scoped_lock lock(mutex_);
        metrics_.total_cycles++;
        if (missed) metrics_.missed_cycles++;

        samples_[sample_head_] = processing_us;
        sample_head_ = (sample_head_ + 1) % kWindowSize;
        if (sample_count_ < kWindowSize) sample_count_++;

        constexpr double alpha = 0.05;
        metrics_.avg_processing_us = (metrics_.total_cycles == 1)
            ? processing_us
            : (alpha * processing_us + (1.0 - alpha) * metrics_.avg_processing_us);
        metrics_.max_processing_us = std::max(metrics_.max_processing_us, processing_us);

        if (last_sample_ns_ != 0 && now_ns > last_sample_ns_) {
            const double dt_s = static_cast<double>(now_ns - last_sample_ns_) * 1e-9;
            if (dt_s > 0.0) {
                const double inst_hz = 1.0 / dt_s;
                metrics_.report_rate_hz = (metrics_.report_rate_hz == 0.0)
                    ? inst_hz
                    : (alpha * inst_hz + (1.0 - alpha) * metrics_.report_rate_hz);
            }
        }
        last_sample_ns_ = now_ns;
    }

    void recordDisconnectRecovery() noexcept {
        std::scoped_lock lock(mutex_);
        metrics_.disconnect_recoveries++;
    }

    EngineMetrics snapshot() const noexcept {
        EngineMetrics out{};
        std::array<double, kWindowSize> sorted{};
        size_t count = 0;
        {
            std::scoped_lock lock(mutex_);
            out = metrics_;
            count = sample_count_;
            for (size_t i = 0; i < count; ++i) {
                sorted[i] = samples_[i];
            }
        }
        if (count > 0) {
            std::sort(sorted.begin(), sorted.begin() + static_cast<std::ptrdiff_t>(count));
            const size_t idx95 = std::min(count - 1, (count * 95) / 100);
            const size_t idx99 = std::min(count - 1, (count * 99) / 100);
            out.p95_processing_us = sorted[idx95];
            out.p99_processing_us = sorted[idx99];
        }
        return out;
    }

    void reset() noexcept {
        std::scoped_lock lock(mutex_);
        metrics_ = {};
        sample_head_ = 0;
        sample_count_ = 0;
        last_sample_ns_ = 0;
    }

private:
    mutable std::mutex mutex_;
    EngineMetrics metrics_{};
    std::array<double, kWindowSize> samples_{};
    size_t sample_head_ = 0;
    size_t sample_count_ = 0;
    uint64_t last_sample_ns_ = 0;
};

} // namespace openmapper::diagnostics
