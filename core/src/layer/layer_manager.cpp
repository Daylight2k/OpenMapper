#include "openmapper/layer/layer_manager.hpp"

namespace openmapper::layer {

void LayerManager::reset(const std::string& default_layer_id) {
    default_layer_id_ = default_layer_id;
    persistent_layer_id_.clear();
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
    } else if (mode == profile::LayerShiftMode::Persistent && active) {
        if (target_layer_id == default_layer_id_) {
            persistent_layer_id_.clear();
        } else {
            persistent_layer_id_ = target_layer_id;
        }
        // Entering a new persistent base layer clears transient toggle overlays cleanly
        toggled_layer_id_.clear();
    }

    // Strict deterministic layer priority: Hold > Toggle > Persistent > Default
    if (!held_layer_id_.empty()) {
        active_layer_id_ = held_layer_id_;
    } else if (!toggled_layer_id_.empty()) {
        active_layer_id_ = toggled_layer_id_;
    } else if (!persistent_layer_id_.empty()) {
        active_layer_id_ = persistent_layer_id_;
    } else {
        active_layer_id_ = default_layer_id_;
    }

    return active_layer_id_ != prev;
}

} // namespace openmapper::layer
