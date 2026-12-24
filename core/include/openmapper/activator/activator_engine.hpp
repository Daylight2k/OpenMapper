#pragma once

#include "openmapper/profile/profile.hpp"

#include <cstdint>

namespace openmapper::activator {

struct ActivatorRuntimeState {
    bool prev_pressed = false;
    bool output_active = false;
    bool fired_this_hold = false;
    uint64_t press_start_ns = 0;
    uint64_t last_press_ns = 0;
    uint64_t last_turbo_toggle_ns = 0;
    uint8_t tap_count = 0;
};

// Deterministic state machine step. Returns true if the activator's action should be active at now_ns.
bool evaluateActivator(
    const profile::ActivatorConfig& cfg,
    ActivatorRuntimeState& state,
    bool input_pressed,
    uint64_t now_ns
) noexcept;

} // namespace openmapper::activator
