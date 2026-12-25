#include "openmapper/remap/mapping_engine.hpp"
#include "openmapper/analog/stick_processor.hpp"
#include "openmapper/output/keyboard_mouse_output.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace openmapper::remap {

MappingEngine::MappingEngine(
    output::IOutputSink& output_sink,
    virtual_device::VirtualDeviceManager* virtual_manager
)
    : output_(output_sink),
      virtual_manager_(virtual_manager),
      macro_runner_(output_sink) {
    macro_runner_.start();
}

Result<profile::ValidationReport> MappingEngine::applyProfile(profile::Profile new_profile) {
    auto report = profile::validateProfile(new_profile);
    if (!report.valid) {
        return Result<profile::ValidationReport>::err("PROFILE_INVALID", report.errors.front());
    }

    auto raw = std::make_shared<const profile::Profile>(std::move(new_profile));
    auto compiled = std::make_shared<CompiledSnapshot>();
    compiled->raw_profile = raw;
    compiled->layers.reserve(raw->layers.size());

    size_t state_cursor = 0;
    size_t group_state_cursor = 0;
    auto isGroupType = [](profile::ActivatorType t) noexcept {
        return t == profile::ActivatorType::SinglePress ||
               t == profile::ActivatorType::Hold ||
               t == profile::ActivatorType::DoublePress ||
               t == profile::ActivatorType::TriplePress ||
               t == profile::ActivatorType::DoubleHold;
    };

    for (const auto& layer : raw->layers) {
        CompiledLayer cl{};
        cl.id = layer.id;
        auto compileStickKeys = [](const profile::StickMapping& sm) {
            CompiledStickKeys vks{};
            if (auto vk = output::keyNameToVirtualKey(sm.key_up)) vks.up_vk = *vk;
            if (auto vk = output::keyNameToVirtualKey(sm.key_down)) vks.down_vk = *vk;
            if (auto vk = output::keyNameToVirtualKey(sm.key_left)) vks.left_vk = *vk;
            if (auto vk = output::keyNameToVirtualKey(sm.key_right)) vks.right_vk = *vk;
            return vks;
        };
        cl.left_stick = layer.left_stick;
        cl.left_stick_vks = compileStickKeys(layer.left_stick);
        cl.right_stick = layer.right_stick;
        cl.right_stick_vks = compileStickKeys(layer.right_stick);
        cl.left_trigger = layer.left_trigger;
        cl.right_trigger = layer.right_trigger;
        cl.gyro = layer.gyro;
        cl.touchpad = layer.touchpad;

        for (const auto& m : layer.mappings) {
            // Check if this button uses explicit M3 priority-cancellation mode vs Advanced Button Mapping group
            bool uses_explicit_cancel = false;
            bool has_any_group_type = false;
            for (const auto& a : m.activators) {
                if (a.cancels_lower_priority) uses_explicit_cancel = true;
                if (isGroupType(a.trigger_type)) has_any_group_type = true;
            }

            size_t layer_group_idx = kNoGroup;
            if (!uses_explicit_cancel && has_any_group_type && cl.button_groups.size() < 32) {
                CompiledButtonGroup bg{};
                bg.input = m.input;
                bg.state_index = group_state_cursor++;
                for (const auto& a : m.activators) {
                    switch (a.trigger_type) {
                        case profile::ActivatorType::SinglePress:
                            bg.config.has_click = true;
                            bg.config.click_pulse_ms = a.click_pulse_ms;
                            break;
                        case profile::ActivatorType::Hold:
                            bg.config.has_hold = true;
                            bg.config.hold_time_ms = a.hold_time_ms;
                            break;
                        case profile::ActivatorType::DoublePress:
                            bg.config.has_double = true;
                            bg.config.double_interval_ms = a.double_press_window_ms;
                            break;
                        case profile::ActivatorType::TriplePress:
                            bg.config.has_triple = true;
                            bg.config.triple_interval_ms = a.double_press_window_ms;
                            break;
                        case profile::ActivatorType::DoubleHold:
                            bg.config.has_double_hold = true;
                            bg.config.double_interval_ms = a.double_press_window_ms;
                            bg.config.double_hold_time_ms = a.hold_time_ms;
                            break;
                        default:
                            break;
                    }
                }
                layer_group_idx = cl.button_groups.size();
                cl.button_groups.push_back(bg);
            }

            for (const auto& a : m.activators) {
                CompiledActivator ca{};
                ca.input = m.input;
                ca.config = a;
                ca.state_index = state_cursor++;
                ca.group_index = (layer_group_idx != kNoGroup && isGroupType(a.trigger_type)) ? layer_group_idx : kNoGroup;
                if (a.action.type == profile::ActionType::Key) {
                    if (auto vk = output::keyNameToVirtualKey(a.action.key_code)) {
                        ca.resolved_vk = *vk;
                    }
                }
                cl.activators.push_back(std::move(ca));
            }
        }
        // Pre-sort activators by priority descending (higher priority evaluates first in hot loop)
        std::stable_sort(cl.activators.begin(), cl.activators.end(),
            [](const CompiledActivator& lhs, const CompiledActivator& rhs) {
                return lhs.config.priority > rhs.config.priority;
            });
        compiled->layers.push_back(std::move(cl));
    }
    compiled->total_activator_states = state_cursor;
    compiled->total_group_states = group_state_cursor;

    {
        std::scoped_lock lock(profile_mutex_);
        active_snapshot_ = compiled;
    }

    // Release any outputs owned by the previous profile so nothing stays stuck (Spec §9.4 & §13.1).
    {
        std::scoped_lock lock(runtime_mutex_);
        macro_runner_.cancelAll();
        output_.releaseAllOwned();
        if (virtual_manager_) {
            virtual_manager_->resetToNeutral();
            const bool needs_virtual =
                raw->output_mode == profile::OutputMode::VirtualController ||
                raw->output_mode == profile::OutputMode::Hybrid;
            if (needs_virtual) {
                (void)virtual_manager_->ensureConnected();
            } else if (virtual_manager_->isConnected()) {
                virtual_manager_->disconnectSafe();
            }
        }
        activator_states_.assign(compiled->total_activator_states, activator::ActivatorRuntimeState{});
        group_states_.assign(compiled->total_group_states, activator::ButtonGroupRuntimeState{});
        layer_manager_.reset(raw->default_layer_id);
        last_seen_snapshot_ = compiled.get();
        mouse_frac_x_ = 0.0f;
        mouse_frac_y_ = 0.0f;
        mouse_jitter_time_sec_ = 0.0f;
        mouse_jitter_last_ns_ = 0;
        mouse_jitter_lat_ = 0.0f;
        mouse_jitter_ax_ = 0.0f;
        left_stick_smoother_.reset();
        right_stick_smoother_.reset();
        flick_stick_.reset();
        gyro_processor_.reset();
        touchpad_processor_.reset();
        if (haptic_active_ && on_haptic_) {
            on_haptic_(0.0f, 0.0f);
        }
        haptic_active_ = false;
        last_haptic_left_ = 0.0f;
        last_haptic_right_ = 0.0f;
    }

    return Result<profile::ValidationReport>::ok(std::move(report));
}

std::shared_ptr<const profile::Profile> MappingEngine::activeProfile() const noexcept {
    std::scoped_lock lock(profile_mutex_);
    return active_snapshot_ ? active_snapshot_->raw_profile : nullptr;
}

std::string MappingEngine::activeLayerId() const {
    std::scoped_lock lock(runtime_mutex_);
    return layer_manager_.activeLayerId();
}

void MappingEngine::setRemappingEnabled(bool enabled) {
    remapping_enabled_.store(enabled, std::memory_order_release);
    if (!enabled) {
        std::scoped_lock lock(runtime_mutex_);
        macro_runner_.cancelAll();
        output_.releaseAllOwned();
        if (virtual_manager_) virtual_manager_->resetToNeutral();
        if (haptic_active_ && on_haptic_) {
            on_haptic_(0.0f, 0.0f);
        }
        haptic_active_ = false;
        last_haptic_left_ = 0.0f;
        last_haptic_right_ = 0.0f;
    }
}

void MappingEngine::setProfileSwitchCallback(std::function<void(const std::string& profile_id)> cb) {
    std::scoped_lock lock(runtime_mutex_);
    on_profile_switch_ = std::move(cb);
}

void MappingEngine::setHapticCallback(std::function<void(float left_motor, float right_motor)> cb) {
    std::scoped_lock lock(runtime_mutex_);
    on_haptic_ = std::move(cb);
}

void MappingEngine::onDeviceDisconnected() {
    std::scoped_lock lock(runtime_mutex_);
    resetRuntimeStateLocked();
}

void MappingEngine::emergencyStop() {
    remapping_enabled_.store(false, std::memory_order_release);
    std::scoped_lock lock(runtime_mutex_);
    resetRuntimeStateLocked();
}

void MappingEngine::resetRuntimeStateLocked() {
    macro_runner_.cancelAll();
    output_.releaseAllOwned();
    if (virtual_manager_) virtual_manager_->resetToNeutral();
    std::fill(activator_states_.begin(), activator_states_.end(), activator::ActivatorRuntimeState{});
    for (auto& gs : group_states_) gs.reset();
    mouse_frac_x_ = 0.0f;
    mouse_frac_y_ = 0.0f;
    mouse_jitter_time_sec_ = 0.0f;
    mouse_jitter_last_ns_ = 0;
    mouse_jitter_lat_ = 0.0f;
    mouse_jitter_ax_ = 0.0f;
    left_stick_smoother_.reset();
    right_stick_smoother_.reset();
    flick_stick_.reset();
    gyro_processor_.reset();
    touchpad_processor_.reset();
    if (haptic_active_ && on_haptic_) {
        on_haptic_(0.0f, 0.0f);
    }
    haptic_active_ = false;
    last_haptic_left_ = 0.0f;
    last_haptic_right_ = 0.0f;
    auto prof = activeProfile();
    if (prof) {
        layer_manager_.reset(prof->default_layer_id);
    }
}

void MappingEngine::processFrame(const ControllerState& state) {
    if (!remapping_enabled_.load(std::memory_order_acquire)) {
        return;
    }

    std::shared_ptr<const CompiledSnapshot> snap;
    {
        std::scoped_lock lock(profile_mutex_);
        snap = active_snapshot_;
    }
    if (!snap || snap->layers.empty()) {
        return;
    }

    std::scoped_lock lock(runtime_mutex_);
    if (last_seen_snapshot_ != snap.get()) {
        activator_states_.assign(snap->total_activator_states, activator::ActivatorRuntimeState{});
        group_states_.assign(snap->total_group_states, activator::ButtonGroupRuntimeState{});
        layer_manager_.reset(snap->raw_profile->default_layer_id);
        last_seen_snapshot_ = snap.get();
    }

    // Resolve active layer (zero allocations)
    size_t active_layer_idx = 0;
    const std::string& target_layer_id = layer_manager_.activeLayerId();
    for (size_t i = 0; i < snap->layers.size(); ++i) {
        if (snap->layers[i].id == target_layer_id) {
            active_layer_idx = i;
            break;
        }
    }

    const auto& layer = snap->layers[active_layer_idx];

    // Process trigger digital thresholds into effective button mask
    ButtonMask effective_buttons = state.buttons;
    const float lt = analog::processTrigger(state.left_trigger, layer.left_trigger);
    const float rt = analog::processTrigger(state.right_trigger, layer.right_trigger);
    if (analog::isTriggerPressed(lt, layer.left_trigger)) effective_buttons |= toMask(ButtonId::BtnLt);
    else effective_buttons &= ~toMask(ButtonId::BtnLt);
    if (analog::isTriggerPressed(rt, layer.right_trigger)) effective_buttons |= toMask(ButtonId::BtnRt);
    else effective_buttons &= ~toMask(ButtonId::BtnRt);

    // Fixed stack-allocated aggregation tables -> ZERO heap allocations in hot loop!
    std::array<const std::string*, 256> bound_key_names{};
    std::array<bool, 256> desired_keys{};
    std::array<uint16_t, 64> bound_vk_list{};
    size_t bound_vk_count = 0;

    uint8_t bound_mouse_mask = 0;
    uint8_t desired_mouse_mask = 0;
    virtual_device::VirtualControllerState virtual_state{};
    bool has_virtual_output = false;
    bool has_virtual_trigger_override = false;
    bool layer_changed = false;
    ButtonMask cancelled_inputs = 0;
    std::string pending_profile_switch;

    // Evaluate per-button mutually-exclusive activator groups once per frame (zero allocations)
    std::array<activator::ButtonGroupOutput, 32> group_outputs{};
    const size_t group_count = std::min(layer.button_groups.size(), group_outputs.size());
    for (size_t gi = 0; gi < group_count; ++gi) {
        const auto& bg = layer.button_groups[gi];
        const bool pressed = hasButton(effective_buttons, bg.input);
        group_outputs[gi] = activator::evaluateButtonGroup(
            bg.config, group_states_[bg.state_index], pressed, state.timestamp_ns
        );
    }

    for (const auto& ca : layer.activators) {
        const bool input_pressed = hasButton(effective_buttons, ca.input);
        auto& rt_state = activator_states_[ca.state_index];
        bool active = false;

        if (ca.group_index < group_count) {
            const auto& gout = group_outputs[ca.group_index];
            switch (ca.config.trigger_type) {
                case profile::ActivatorType::SinglePress: active = gout.click_active; break;
                case profile::ActivatorType::Hold:        active = gout.hold_active; break;
                case profile::ActivatorType::DoublePress: active = gout.double_active; break;
                case profile::ActivatorType::TriplePress: active = gout.triple_active; break;
                case profile::ActivatorType::DoubleHold:  active = gout.double_hold_active; break;
                default: break;
            }
        } else {
            active = activator::evaluateActivator(ca.config, rt_state, input_pressed, state.timestamp_ns);
        }

        // Activator priority cancellation: if a higher-priority activator already claimed this input, suppress lower ones.
        if (hasButton(cancelled_inputs, ca.input)) {
            active = false;
        } else if (active && ca.config.cancels_lower_priority) {
            cancelled_inputs |= toMask(ca.input);
        }

        switch (ca.config.action.type) {
            case profile::ActionType::Key: {
                const uint16_t vk = ca.resolved_vk;
                if (vk > 0 && vk < 256) {
                    if (bound_key_names[vk] == nullptr) {
                        bound_key_names[vk] = &ca.config.action.key_code;
                        if (bound_vk_count < bound_vk_list.size()) {
                            bound_vk_list[bound_vk_count++] = vk;
                        }
                    }
                    if (active) desired_keys[vk] = true;
                }
                break;
            }
            case profile::ActionType::MouseButton: {
                const uint8_t bit = static_cast<uint8_t>(1u << static_cast<uint8_t>(ca.config.action.mouse_button));
                bound_mouse_mask |= bit;
                if (active) desired_mouse_mask |= bit;
                break;
            }
            case profile::ActionType::VirtualButton: {
                has_virtual_output = true;
                if (active) {
                    virtual_state.buttons |= toMask(ca.config.action.virtual_button);
                }
                break;
            }
            case profile::ActionType::VirtualAxis: {
                has_virtual_output = true;
                if (active) {
                    const float v = ca.config.action.axis_value;
                    switch (ca.config.action.virtual_axis) {
                        case profile::VirtualAxisId::LeftStickX:  virtual_state.left_stick.x = v; break;
                        case profile::VirtualAxisId::LeftStickY:  virtual_state.left_stick.y = v; break;
                        case profile::VirtualAxisId::RightStickX: virtual_state.right_stick.x = v; break;
                        case profile::VirtualAxisId::RightStickY: virtual_state.right_stick.y = v; break;
                        case profile::VirtualAxisId::LeftTrigger:
                            virtual_state.left_trigger = std::clamp(v, 0.0f, 1.0f);
                            has_virtual_trigger_override = true;
                            break;
                        case profile::VirtualAxisId::RightTrigger:
                            virtual_state.right_trigger = std::clamp(v, 0.0f, 1.0f);
                            has_virtual_trigger_override = true;
                            break;
                    }
                }
                break;
            }
            case profile::ActionType::LayerShift:
                if (layer_manager_.applyShift(ca.config.action.target_layer_id, ca.config.action.layer_mode, active)) {
                    layer_changed = true;
                }
                break;
            case profile::ActionType::Macro:
                if (active && !rt_state.fired_this_hold) {
                    macro_runner_.enqueue(ca.config.action.macro_steps);
                    rt_state.fired_this_hold = true;
                } else if (!active) {
                    rt_state.fired_this_hold = false;
                }
                break;
            case profile::ActionType::ProfileSwitch:
                if (active && !rt_state.fired_this_hold) {
                    pending_profile_switch = ca.config.action.target_profile_id;
                    rt_state.fired_this_hold = true;
                } else if (!active) {
                    rt_state.fired_this_hold = false;
                }
                break;
            default:
                break;
        }
    }

    if (!pending_profile_switch.empty() && on_profile_switch_) {
        on_profile_switch_(pending_profile_switch);
        return;
    }

    if (layer_changed) {
        output_.releaseAllOwned();
        if (virtual_manager_) virtual_manager_->resetToNeutral();
        for (auto& gs : group_states_) gs.reset();
        mouse_frac_x_ = 0.0f;
        mouse_frac_y_ = 0.0f;
        return;
    }

    auto bindKeyState = [&](uint16_t vk, const std::string& key_name, bool pressed) {
        if (vk > 0 && vk < 256) {
            if (bound_key_names[vk] == nullptr) {
                bound_key_names[vk] = &key_name;
                if (bound_vk_count < bound_vk_list.size()) {
                    bound_vk_list[bound_vk_count++] = vk;
                }
            }
            if (pressed) desired_keys[vk] = true;
        }
    };

    // Stick -> Keyboard (WASD / directional keys), Mouse (sub-pixel accumulated + optional organic XY jitter), FlickStick, or VirtualStick
    auto nextJitterNoise = [&]() -> float {
        uint32_t x = mouse_jitter_rng_;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        mouse_jitter_rng_ = (x != 0u) ? x : 0x9E3779B9u;
        // Map to [-1.0f, 1.0f]
        return (static_cast<float>(mouse_jitter_rng_ & 0xFFFFu) / 32767.5f) - 1.0f;
    };

    auto applyStick = [&](const StickState& raw_stick, const profile::StickMapping& sm, const CompiledStickKeys& vks, analog::StickSmoother& smoother, bool is_left) {
        const auto processed = smoother.update(analog::processStick(raw_stick, sm.config), sm.config.smoothing);

        if (sm.output_mode == profile::StickOutputMode::None) return;
        if (sm.output_mode == profile::StickOutputMode::Keyboard) {
            const float thresh = std::clamp(sm.key_threshold, 0.05f, 0.95f);
            bindKeyState(vks.up_vk,    sm.key_up,    processed.y >= thresh);
            bindKeyState(vks.down_vk,  sm.key_down,  processed.y <= -thresh);
            bindKeyState(vks.right_vk, sm.key_right, processed.x >= thresh);
            bindKeyState(vks.left_vk,  sm.key_left,  processed.x <= -thresh);
        } else if (sm.output_mode == profile::StickOutputMode::Mouse) {
            if (processed.x == 0.0f && processed.y == 0.0f) {
                mouse_frac_x_ = 0.0f;
                mouse_frac_y_ = 0.0f;
                mouse_jitter_last_ns_ = state.timestamp_ns;
                return;
            }
            float vx = processed.x * sm.mouse_speed;
            float vy = -processed.y * sm.mouse_speed;

            if (sm.haptic_feedback && sm.haptic_strength > 0.0f) {
                const float speed = std::hypot(vx, vy);
                if (speed > 0.0001f) {
                    float dt_sec = 0.004f;
                    if (mouse_jitter_last_ns_ > 0 && state.timestamp_ns > mouse_jitter_last_ns_) {
                        dt_sec = std::clamp(
                            static_cast<float>(state.timestamp_ns - mouse_jitter_last_ns_) * 1e-9f,
                            0.0005f,
                            0.05f);
                    }
                    mouse_jitter_last_ns_ = state.timestamp_ns;
                    mouse_jitter_time_sec_ += dt_sec;
                    if (mouse_jitter_time_sec_ > 1000.0f) {
                        mouse_jitter_time_sec_ -= 1000.0f;
                    }

                    // Smooth micro-noise (EMA) combined with incommensurate low-frequency waves
                    // so stick-to-mouse trajectories gently weave instead of moving in a robotic straight line.
                    const float alpha = std::clamp(dt_sec * 18.0f, 0.05f, 0.5f);
                    mouse_jitter_lat_ += (nextJitterNoise() - mouse_jitter_lat_) * alpha;
                    mouse_jitter_ax_  += (nextJitterNoise() - mouse_jitter_ax_)  * alpha;

                    const float lateral_wave =
                        0.55f * std::sin(mouse_jitter_time_sec_ * 9.3f + 0.7f) +
                        0.30f * std::sin(mouse_jitter_time_sec_ * 21.7f + 2.1f) +
                        0.15f * mouse_jitter_lat_;
                    const float axial_wave =
                        0.60f * std::sin(mouse_jitter_time_sec_ * 7.1f + 1.4f) +
                        0.40f * mouse_jitter_ax_;

                    const float strength = std::clamp(sm.haptic_strength, 0.0f, 1.0f);
                    const float inv_speed = 1.0f / speed;
                    const float perp_x = -vy * inv_speed;
                    const float perp_y =  vx * inv_speed;

                    const float lateral_offset = lateral_wave * speed * strength * 0.45f;
                    const float axial_scale = 1.0f + axial_wave * strength * 0.18f;

                    vx = vx * axial_scale + perp_x * lateral_offset;
                    vy = vy * axial_scale + perp_y * lateral_offset;
                }
            }

            mouse_frac_x_ += vx;
            mouse_frac_y_ += vy;
            const int32_t dx = static_cast<int32_t>(std::trunc(mouse_frac_x_));
            const int32_t dy = static_cast<int32_t>(std::trunc(mouse_frac_y_));
            mouse_frac_x_ -= static_cast<float>(dx);
            mouse_frac_y_ -= static_cast<float>(dy);
            if (dx != 0 || dy != 0) {
                output_.moveMouseRelative(dx, dy);
            }
        } else if (sm.output_mode == profile::StickOutputMode::FlickStick) {
            const int32_t dx = flick_stick_.update(processed, state.timestamp_ns, sm.flick_stick);
            if (dx != 0) {
                output_.moveMouseRelative(dx, 0);
            }
        } else if (sm.output_mode == profile::StickOutputMode::VirtualStick) {
            has_virtual_output = true;
            if (is_left) virtual_state.left_stick = processed;
            else virtual_state.right_stick = processed;
        }
    };

    applyStick(state.left_stick, layer.left_stick, layer.left_stick_vks, left_stick_smoother_, true);
    applyStick(state.right_stick, layer.right_stick, layer.right_stick_vks, right_stick_smoother_, false);

    // Gyroscope processing (Gyro-to-Mouse / Gyro-to-Stick, gated by activation button)
    if (state.gyro && layer.gyro.output_mode != sensors::GyroOutputMode::None) {
        const auto gout = gyro_processor_.update(*state.gyro, effective_buttons, state.timestamp_ns, layer.gyro);
        if (gout.active) {
            if (layer.gyro.output_mode == sensors::GyroOutputMode::Mouse) {
                if (gout.mouse_dx != 0 || gout.mouse_dy != 0) {
                    output_.moveMouseRelative(gout.mouse_dx, gout.mouse_dy);
                }
            } else if (layer.gyro.output_mode == sensors::GyroOutputMode::VirtualRightStick) {
                has_virtual_output = true;
                virtual_state.right_stick = gout.stick;
            } else if (layer.gyro.output_mode == sensors::GyroOutputMode::VirtualLeftStick) {
                has_virtual_output = true;
                virtual_state.left_stick = gout.stick;
            }
        }
    }

    // Touchpad processing (Touchpad-to-Mouse / Touchpad-to-Stick)
    if (state.touchpad && layer.touchpad.output_mode != sensors::TouchpadOutputMode::None) {
        const auto tout = touchpad_processor_.update(*state.touchpad, layer.touchpad);
        if (layer.touchpad.output_mode == sensors::TouchpadOutputMode::Mouse) {
            if (tout.mouse_dx != 0 || tout.mouse_dy != 0) {
                output_.moveMouseRelative(tout.mouse_dx, tout.mouse_dy);
            }
        } else if (layer.touchpad.output_mode == sensors::TouchpadOutputMode::VirtualRightStick && tout.touching) {
            has_virtual_output = true;
            virtual_state.right_stick = tout.stick;
        }
    }

    if (on_haptic_ && haptic_active_) {
        on_haptic_(0.0f, 0.0f);
        haptic_active_ = false;
        last_haptic_left_ = 0.0f;
        last_haptic_right_ = 0.0f;
    }

    for (size_t i = 0; i < bound_vk_count; ++i) {
        const uint16_t vk = bound_vk_list[i];
        if (!desired_keys[vk] && macro_runner_.isKeyHeld(vk)) {
            continue;
        }
        output_.setKeyState(*bound_key_names[vk], desired_keys[vk]);
    }

    for (uint8_t mb = 0; mb < 5; ++mb) {
        const uint8_t bit = static_cast<uint8_t>(1u << mb);
        if (bound_mouse_mask & bit) {
            output_.setMouseButtonState(
                static_cast<profile::MouseButtonId>(mb),
                (desired_mouse_mask & bit) != 0
            );
        }
    }

    // Submit Virtual Xbox 360 state when profile uses virtual output or virtual bindings
    const auto mode = snap->raw_profile->output_mode;
    if (virtual_manager_ && virtual_manager_->isConnected() &&
        (has_virtual_output || mode == profile::OutputMode::VirtualController || mode == profile::OutputMode::Hybrid)) {
        if (!has_virtual_trigger_override) {
            virtual_state.left_trigger = lt;
            virtual_state.right_trigger = rt;
        }
        virtual_manager_->submitState(virtual_state);
    }
}

} // namespace openmapper::remap
