#include "openmapper/layer/layer_manager.hpp"

namespace openmapper::layer {

void LayerManager::reset(const std::string& default_layer_id) {
    default_layer_id_ = default_layer_id;
    active_layer_id_ = default_layer_id;
    held_layer_id_.clear();
    toggled_layer_id_.clear();
}

bool LayerManager::applyShift(const std::string& target_layer_id, profile::LayerShiftMode mode, bool active) {
    const std::string prev = active_layer_id_;

    if (mode == profile::LayerShiftMode::Hold) {
        if (active) {
            held_layer_id_ = target_layer_id;
        } else if (held_layer_id_ == target_layer_id) {
            held_layer_id_.clear();
        }
    } else if (mode == profile::LayerShiftMode::Toggle && active) {
        if (toggled_layer_id_ == target_layer_id) {
            toggled_layer_id_.clear();
        } else {
            toggled_layer_id_ = target_layer_id;
        }
    }

    if (!held_layer_id_.empty()) {
        active_layer_id_ = held_layer_id_;
    } else if (!toggled_layer_id_.empty()) {
        active_layer_id_ = toggled_layer_id_;
    } else {
        active_layer_id_ = default_layer_id_;
    }

    return active_layer_id_ != prev;
}

} // namespace openmapper::layer
