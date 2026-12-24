#pragma once

#include "openmapper/profile/profile.hpp"

#include <string>

namespace openmapper::layer {

class LayerManager {
public:
    void reset(const std::string& default_layer_id);

    // Apply a layer shift request. Returns true if the active layer changed.
    bool applyShift(const std::string& target_layer_id, profile::LayerShiftMode mode, bool active);

    const std::string& activeLayerId() const noexcept { return active_layer_id_; }
    const std::string& defaultLayerId() const noexcept { return default_layer_id_; }

private:
    std::string default_layer_id_ = "main";
    std::string persistent_layer_id_;
    std::string active_layer_id_ = "main";
    std::string held_layer_id_;
    std::string toggled_layer_id_;
};

} // namespace openmapper::layer
