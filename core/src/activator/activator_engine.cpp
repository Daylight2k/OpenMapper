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

        case profile::ActivatorType::DoubleHold:
            // Handled via per-button group state machine evaluateButtonGroup().
            return false;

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

ButtonGroupOutput evaluateButtonGroup(
    const ButtonGroupConfig& cfg,
    ButtonGroupRuntimeState& st,
    bool pressed,
    uint64_t now_ns
) noexcept {
    ButtonGroupOutput out{};

    // §2.1 Fast-path: If only Click (SinglePress) is bound on this source button,
    // output directly mirrors physical button press/hold/release with 0ms latency.
    if (cfg.has_click && !cfg.has_hold && !cfg.has_double && !cfg.has_triple && !cfg.has_double_hold) {
        st.prev_pressed = pressed;
        out.click_active = pressed;
        return out;
    }

    const bool rising = pressed && !st.prev_pressed;
    const bool falling = !pressed && st.prev_pressed;
    st.prev_pressed = pressed;

    const uint64_t hold_ns = msToNs(cfg.hold_time_ms > 0 ? cfg.hold_time_ms : 500);
    const uint64_t double_ns = msToNs(cfg.double_interval_ms > 0 ? cfg.double_interval_ms : 250);
    const uint64_t triple_ns = msToNs(cfg.triple_interval_ms > 0 ? cfg.triple_interval_ms : 250);
    const uint64_t double_hold_ns = msToNs(cfg.double_hold_time_ms > 0 ? cfg.double_hold_time_ms : 500);
    const uint64_t pulse_ns = msToNs(cfg.click_pulse_ms >= 10 ? cfg.click_pulse_ms : 10);

    auto startPulse = [&](ResolvedActivatorKind kind) noexcept {
        st.pulse_kind = kind;
        st.pulse_end_ns = now_ns + pulse_ns;
    };

    // Expire finished non-blocking pulse
    if (st.pulse_kind != ResolvedActivatorKind::None && now_ns >= st.pulse_end_ns) {
        st.pulse_kind = ResolvedActivatorKind::None;
        st.pulse_end_ns = 0;
    }

    switch (st.phase) {
        case GroupPhase::Idle: {
            if (rising) {
                // Cancel any lingering pulse from a previous cycle cleanly before starting a new cycle.
                st.pulse_kind = ResolvedActivatorKind::None;
                st.pulse_end_ns = 0;
                st.tap_count = 1;
                st.press_start_ns = now_ns;
                st.phase = GroupPhase::Pressed;
            }
            break;
        }

        case GroupPhase::Pressed: {
            // Check Hold threshold on first press
            if (pressed && cfg.has_hold && st.tap_count == 1 && (now_ns - st.press_start_ns) >= hold_ns) {
                st.phase = GroupPhase::HoldActive;
                st.held_kind = ResolvedActivatorKind::Hold;
                st.tap_count = 0;
                break;
            }

            // Check Double Hold (Click + Hold) threshold on second press
            if (pressed && cfg.has_double_hold && st.tap_count == 2 && (now_ns - st.press_start_ns) >= double_hold_ns) {
                st.phase = GroupPhase::HoldActive;
                st.held_kind = ResolvedActivatorKind::DoubleHold;
                st.tap_count = 0;
                break;
            }

            // Immediate resolution when maximum configured tap count is reached
            if (pressed && cfg.has_triple && st.tap_count >= 3) {
                st.phase = GroupPhase::ResolvedPressed;
                st.held_kind = ResolvedActivatorKind::TripleClick;
                startPulse(ResolvedActivatorKind::TripleClick);
                st.tap_count = 0;
                break;
            }
            if (pressed && cfg.has_double && !cfg.has_triple && !cfg.has_double_hold && st.tap_count == 2) {
                st.phase = GroupPhase::ResolvedPressed;
                st.held_kind = ResolvedActivatorKind::DoubleClick;
                startPulse(ResolvedActivatorKind::DoubleClick);
                st.tap_count = 0;
                break;
            }

            if (falling || !pressed) {
                const bool needs_more_taps =
                    (st.tap_count == 1 && (cfg.has_double || cfg.has_triple || cfg.has_double_hold)) ||
                    (st.tap_count == 2 && cfg.has_triple);

                if (!needs_more_taps) {
                    // Released before hold/double-hold threshold -> fire Click or DoubleClick cleanly
                    if (st.tap_count == 1 && cfg.has_click) {
                        startPulse(ResolvedActivatorKind::Click);
                    } else if (st.tap_count == 2 && cfg.has_double) {
                        startPulse(ResolvedActivatorKind::DoubleClick);
                    } else if (st.tap_count >= 3 && cfg.has_triple) {
                        startPulse(ResolvedActivatorKind::TripleClick);
                    }
                    st.tap_count = 0;
                    st.phase = GroupPhase::Idle;
                } else {
                    st.last_release_ns = now_ns;
                    st.phase = GroupPhase::WaitingNextTap;
                }
            }
            break;
        }

        case GroupPhase::WaitingNextTap: {
            const uint64_t window_ns = (st.tap_count == 2 && cfg.has_triple) ? triple_ns : double_ns;
            if (rising) {
                if ((now_ns - st.last_release_ns) <= window_ns) {
                    st.tap_count++;
                    st.press_start_ns = now_ns;
                    st.phase = GroupPhase::Pressed;
                    // Check immediate resolution on rising edge of final tap (unless DoubleHold must wait on tap 2)
                    if (cfg.has_triple && st.tap_count >= 3) {
                        st.phase = GroupPhase::ResolvedPressed;
                        st.held_kind = ResolvedActivatorKind::TripleClick;
                        startPulse(ResolvedActivatorKind::TripleClick);
                        st.tap_count = 0;
                    } else if (cfg.has_double && !cfg.has_triple && !cfg.has_double_hold && st.tap_count == 2) {
                        st.phase = GroupPhase::ResolvedPressed;
                        st.held_kind = ResolvedActivatorKind::DoubleClick;
                        startPulse(ResolvedActivatorKind::DoubleClick);
                        st.tap_count = 0;
                    }
                } else {
                    // Window expired before this new press -> emit pending tap, then start fresh cycle
                    if (st.tap_count == 1 && cfg.has_click) {
                        startPulse(ResolvedActivatorKind::Click);
                    } else if (st.tap_count == 2 && cfg.has_double) {
                        startPulse(ResolvedActivatorKind::DoubleClick);
                    }
                    st.tap_count = 1;
                    st.press_start_ns = now_ns;
                    st.phase = GroupPhase::Pressed;
                }
            } else if ((now_ns - st.last_release_ns) > window_ns) {
                if (st.tap_count == 1 && cfg.has_click) {
                    startPulse(ResolvedActivatorKind::Click);
                } else if (st.tap_count == 2 && cfg.has_double) {
                    startPulse(ResolvedActivatorKind::DoubleClick);
                }
                st.tap_count = 0;
                st.phase = GroupPhase::Idle;
            }
            break;
        }

        case GroupPhase::HoldActive: {
            if (!pressed) {
                st.held_kind = ResolvedActivatorKind::None;
                st.phase = GroupPhase::Idle;
            }
            break;
        }

        case GroupPhase::ResolvedPressed: {
            if (!pressed) {
                st.held_kind = ResolvedActivatorKind::None;
                st.phase = GroupPhase::Idle;
            }
            break;
        }
    }

    auto markKind = [&](ResolvedActivatorKind k) noexcept {
        switch (k) {
            case ResolvedActivatorKind::Click:       out.click_active = true; break;
            case ResolvedActivatorKind::Hold:        out.hold_active = true; break;
            case ResolvedActivatorKind::DoubleClick: out.double_active = true; break;
            case ResolvedActivatorKind::TripleClick: out.triple_active = true; break;
            case ResolvedActivatorKind::DoubleHold:  out.double_hold_active = true; break;
            case ResolvedActivatorKind::None:        break;
        }
    };

    markKind(st.held_kind);
    markKind(st.pulse_kind);
    return out;
}

} // namespace openmapper::activator
