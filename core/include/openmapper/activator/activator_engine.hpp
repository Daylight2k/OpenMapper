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

// Deterministic single-activator state machine step (Toggle, Turbo, Release, LongPress, or legacy mode).
bool evaluateActivator(
    const profile::ActivatorConfig& cfg,
    ActivatorRuntimeState& state,
    bool input_pressed,
    uint64_t now_ns
) noexcept;

// --- Advanced Button Mapping: Per-Button Mutually-Exclusive Group State Machine ---
// Resolves Click (SinglePress), Hold, DoubleClick, and TripleClick on the same source button
// without overlap, blocking sleeps, timers, or heap allocations.

enum class GroupPhase : uint8_t {
    Idle = 0,
    Pressed,
    WaitingNextTap,
    HoldActive,
    ResolvedPressed
};

enum class ResolvedActivatorKind : uint8_t {
    None = 0,
    Click,
    Hold,
    DoubleClick,
    TripleClick,
    DoubleHold
};

struct ButtonGroupConfig {
    bool has_click = false;
    bool has_hold = false;
    bool has_double = false;
    bool has_triple = false;
    bool has_double_hold = false;
    uint32_t hold_time_ms = 500;
    uint32_t double_interval_ms = 250;
    uint32_t triple_interval_ms = 250;
    uint32_t double_hold_time_ms = 500;
    uint32_t click_pulse_ms = 35;
};

struct ButtonGroupRuntimeState {
    GroupPhase phase = GroupPhase::Idle;
    bool prev_pressed = false;
    uint8_t tap_count = 0;
    uint64_t press_start_ns = 0;
    uint64_t last_release_ns = 0;
    ResolvedActivatorKind held_kind = ResolvedActivatorKind::None;
    ResolvedActivatorKind pulse_kind = ResolvedActivatorKind::None;
    uint64_t pulse_end_ns = 0;

    void reset() noexcept { *this = ButtonGroupRuntimeState{}; }
};

struct ButtonGroupOutput {
    bool click_active = false;
    bool hold_active = false;
    bool double_active = false;
    bool triple_active = false;
    bool double_hold_active = false;
};

ButtonGroupOutput evaluateButtonGroup(
    const ButtonGroupConfig& cfg,
    ButtonGroupRuntimeState& state,
    bool input_pressed,
    uint64_t now_ns
) noexcept;

} // namespace openmapper::activator
