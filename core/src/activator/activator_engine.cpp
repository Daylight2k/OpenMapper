#include "openmapper/activator/activator_engine.hpp"

namespace openmapper::activator {

namespace {
constexpr uint64_t msToNs(uint32_t ms) noexcept {
    return static_cast<uint64_t>(ms) * 1'000'000ULL;
}
} // namespace

bool evaluateActivator(
    const profile::ActivatorConfig& cfg,
    ActivatorRuntimeState& st,
    bool pressed,
    uint64_t now_ns
) noexcept {
    const bool rising = pressed && !st.prev_pressed;
    const bool falling = !pressed && st.prev_pressed;
    st.prev_pressed = pressed;

    switch (cfg.trigger_type) {
        case profile::ActivatorType::SinglePress:
            st.output_active = pressed;
            return st.output_active;

        case profile::ActivatorType::Hold: {
            if (rising) {
                st.press_start_ns = now_ns;
                st.output_active = false;
            }
            if (pressed && (now_ns - st.press_start_ns) >= msToNs(cfg.hold_time_ms)) {
                st.output_active = true;
            }
            if (falling || !pressed) {
                st.output_active = false;
            }
            return st.output_active;
        }

        case profile::ActivatorType::LongPress: {
            if (rising) {
                st.press_start_ns = now_ns;
                st.fired_this_hold = false;
                st.output_active = false;
            }
            if (pressed && !st.fired_this_hold &&
                (now_ns - st.press_start_ns) >= msToNs(cfg.hold_time_ms)) {
                st.fired_this_hold = true;
                st.output_active = true;
            } else {
                st.output_active = false;
            }
            if (!pressed) {
                st.fired_this_hold = false;
                st.output_active = false;
            }
            return st.output_active;
        }

        case profile::ActivatorType::DoublePress: {
            if (rising) {
                if (st.tap_count == 1 && (now_ns - st.last_press_ns) <= msToNs(cfg.double_press_window_ms)) {
                    st.tap_count = 2;
                    st.output_active = true;
                } else {
                    st.tap_count = 1;
                    st.last_press_ns = now_ns;
                    st.output_active = false;
                }
            } else if (!pressed) {
                st.output_active = false;
                if (st.tap_count == 2) {
                    st.tap_count = 0;
                } else if (st.tap_count == 1 && (now_ns - st.last_press_ns) > msToNs(cfg.double_press_window_ms)) {
                    st.tap_count = 0;
                }
            }
            return st.output_active;
        }

        case profile::ActivatorType::TriplePress: {
            if (rising) {
                if (st.tap_count > 0 && (now_ns - st.last_press_ns) <= msToNs(cfg.double_press_window_ms)) {
                    st.tap_count++;
                    st.last_press_ns = now_ns;
                    st.output_active = (st.tap_count >= 3);
                } else {
                    st.tap_count = 1;
                    st.last_press_ns = now_ns;
                    st.output_active = false;
                }
            } else if (!pressed) {
                st.output_active = false;
                if (st.tap_count >= 3) {
                    st.tap_count = 0;
                } else if (st.tap_count > 0 && (now_ns - st.last_press_ns) > msToNs(cfg.double_press_window_ms)) {
                    st.tap_count = 0;
                }
            }
            return st.output_active;
        }

        case profile::ActivatorType::Release: {
            st.output_active = falling;
            return st.output_active;
        }

        case profile::ActivatorType::Toggle: {
            if (rising) {
                st.output_active = !st.output_active;
            }
            return st.output_active;
        }

        case profile::ActivatorType::Turbo: {
            if (!pressed) {
                st.output_active = false;
                return false;
            }
            if (rising) {
                st.output_active = true;
                st.last_turbo_toggle_ns = now_ns;
                return true;
            }
            const uint64_t half_period_ns = msToNs(cfg.turbo_interval_ms >= 20 ? cfg.turbo_interval_ms : 20) / 2;
            if ((now_ns - st.last_turbo_toggle_ns) >= half_period_ns) {
                st.output_active = !st.output_active;
                st.last_turbo_toggle_ns = now_ns;
            }
            return st.output_active;
        }
    }
    return false;
}

} // namespace openmapper::activator
