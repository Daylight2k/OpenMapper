#include "openmapper/remap/mapping_engine.hpp"
#include "openmapper/analog/stick_processor.hpp"

#include <cmath>
#include <unordered_set>

namespace openmapper::remap {

namespace {

uint64_t makeActivatorKey(size_t layer_idx, size_t mapping_idx, size_t activator_idx) noexcept {
    return (static_cast<uint64_t>(layer_idx) << 32) |
           (static_cast<uint64_t>(mapping_idx) << 16) |
           static_cast<uint64_t>(activator_idx);
}

} // namespace

MappingEngine::MappingEngine(output::IOutputSink& output_sink)
    : output_(output_sink), macro_runner_(output_sink) {
    macro_runner_.start();
}

Result<profile::ValidationReport> MappingEngine::applyProfile(profile::Profile new_profile) {
    auto report = profile::validateProfile(new_profile);
    if (!report.valid) {
        return Result<profile::ValidationReport>::err("PROFILE_INVALID", report.errors.front());
    }

    auto snapshot = std::make_shared<const profile::Profile>(std::move(new_profile));

    {
        std::scoped_lock lock(profile_mutex_);
        active_profile_ = snapshot;
    }

    // Release any outputs owned by the previous profile so nothing stays stuck (Spec §9.4 & §13.1).
    {
        std::scoped_lock lock(runtime_mutex_);
        macro_runner_.cancelAll();
        output_.releaseAllOwned();
        activator_states_.clear();
        layer_manager_.reset(snapshot->default_layer_id);
        last_applied_profile_id_ = snapshot->id;
    }

    return Result<profile::ValidationReport>::ok(std::move(report));
}

std::shared_ptr<const profile::Profile> MappingEngine::activeProfile() const noexcept {
    std::scoped_lock lock(profile_mutex_);
    return active_profile_;
}

std::string MappingEngine::activeLayerId() const {
    std::scoped_lock lock(runtime_mutex_);
    return layer_manager_.activeLayerId();
}

void MappingEngine::setRemappingEnabled(bool enabled) {
    remapping_enabled_.store(enabled, std::memory_order_release);
    if (!enabled) {
        std::scoped_lock lock(runtime_mutex_);
        output_.releaseAllOwned();
    }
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
    activator_states_.clear();
    auto prof = activeProfile();
    if (prof) {
        layer_manager_.reset(prof->default_layer_id);
    }
}

void MappingEngine::processFrame(const ControllerState& state) {
    if (!remapping_enabled_.load(std::memory_order_acquire)) {
        return;
    }

    const auto prof = activeProfile();
    if (!prof || prof->layers.empty()) {
        return;
    }

    std::scoped_lock lock(runtime_mutex_);

    // Resolve active layer
    size_t active_layer_idx = 0;
    const std::string& target_layer_id = layer_manager_.activeLayerId();
    for (size_t i = 0; i < prof->layers.size(); ++i) {
        if (prof->layers[i].id == target_layer_id) {
            active_layer_idx = i;
            break;
        }
    }

    const auto& layer = prof->layers[active_layer_idx];

    // Process trigger digital thresholds into effective button mask
    ButtonMask effective_buttons = state.buttons;
    const float lt = analog::processTrigger(state.left_trigger, layer.left_trigger);
    const float rt = analog::processTrigger(state.right_trigger, layer.right_trigger);
    if (analog::isTriggerPressed(lt, layer.left_trigger)) effective_buttons |= toMask(ButtonId::BtnLt);
    else effective_buttons &= ~toMask(ButtonId::BtnLt);
    if (analog::isTriggerPressed(rt, layer.right_trigger)) effective_buttons |= toMask(ButtonId::BtnRt);
    else effective_buttons &= ~toMask(ButtonId::BtnRt);

    // Aggregate desired outputs for this frame so two mappings to the same key don't fight
    std::unordered_set<std::string> desired_keys;
    std::unordered_set<uint8_t> desired_mouse_buttons;
    std::unordered_set<std::string> all_bound_keys;
    std::unordered_set<uint8_t> all_bound_mouse_buttons;
    bool layer_changed = false;

    for (size_t m_idx = 0; m_idx < layer.mappings.size(); ++m_idx) {
        const auto& mapping = layer.mappings[m_idx];
        const bool input_pressed = hasButton(effective_buttons, mapping.input);

        for (size_t a_idx = 0; a_idx < mapping.activators.size(); ++a_idx) {
            const auto& act_cfg = mapping.activators[a_idx];
            const uint64_t key = makeActivatorKey(active_layer_idx, m_idx, a_idx);
            auto& rt_state = activator_states_[key];

            const bool active = activator::evaluateActivator(act_cfg, rt_state, input_pressed, state.timestamp_ns);

            switch (act_cfg.action.type) {
                case profile::ActionType::Key:
                    all_bound_keys.insert(act_cfg.action.key_code);
                    if (active) desired_keys.insert(act_cfg.action.key_code);
                    break;
                case profile::ActionType::MouseButton:
                    all_bound_mouse_buttons.insert(static_cast<uint8_t>(act_cfg.action.mouse_button));
                    if (active) desired_mouse_buttons.insert(static_cast<uint8_t>(act_cfg.action.mouse_button));
                    break;
                case profile::ActionType::LayerShift:
                    if (layer_manager_.applyShift(act_cfg.action.target_layer_id, act_cfg.action.layer_mode, active)) {
                        layer_changed = true;
                    }
                    break;
                case profile::ActionType::Macro:
                    if (active && !rt_state.fired_this_hold) {
                        macro_runner_.enqueue(act_cfg.action.macro_steps);
                        rt_state.fired_this_hold = true;
                    } else if (!active) {
                        rt_state.fired_this_hold = false;
                    }
                    break;
                default:
                    break;
            }
        }
    }

    if (layer_changed) {
        // Release all owned outputs cleanly on layer transition to prevent stuck keys (Spec §5.2).
        output_.releaseAllOwned();
        return;
    }

    for (const auto& k : all_bound_keys) {
        output_.setKeyState(k, desired_keys.contains(k));
    }
    for (uint8_t mb : all_bound_mouse_buttons) {
        output_.setMouseButtonState(
            static_cast<profile::MouseButtonId>(mb),
            desired_mouse_buttons.contains(mb)
        );
    }

    // Stick -> Mouse movement processing
    auto applyStickMouse = [&](const StickState& raw_stick, const profile::StickMapping& sm) {
        if (sm.output_mode != profile::StickOutputMode::Mouse) return;
        const auto processed = analog::processStick(raw_stick, sm.config);
        const int32_t dx = static_cast<int32_t>(std::lround(processed.x * sm.mouse_speed));
        // Screen Y increases downward, while normalized stick +Y is upward
        const int32_t dy = static_cast<int32_t>(std::lround(-processed.y * sm.mouse_speed));
        if (dx != 0 || dy != 0) {
            output_.moveMouseRelative(dx, dy);
        }
    };

    applyStickMouse(state.left_stick, layer.left_stick);
    applyStickMouse(state.right_stick, layer.right_stick);
}

} // namespace openmapper::remap
