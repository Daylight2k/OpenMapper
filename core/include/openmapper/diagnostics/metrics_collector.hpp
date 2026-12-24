#pragma once

#include "openmapper/domain/types.hpp"

#include <algorithm>
#include <cstdint>
#include <mutex>

namespace openmapper::diagnostics {

class MetricsCollector {
public:
    void recordCycle(double processing_us, uint64_t now_ns, bool missed = false) noexcept {
        std::scoped_lock lock(mutex_);
        metrics_.total_cycles++;
        if (missed) metrics_.missed_cycles++;

        // Exponential moving average for smooth reporting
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

    EngineMetrics snapshot() const noexcept {
        std::scoped_lock lock(mutex_);
        return metrics_;
    }

    void reset() noexcept {
        std::scoped_lock lock(mutex_);
        metrics_ = {};
        last_sample_ns_ = 0;
    }

private:
    mutable std::mutex mutex_;
    EngineMetrics metrics_{};
    uint64_t last_sample_ns_ = 0;
};

} // namespace openmapper::diagnostics
