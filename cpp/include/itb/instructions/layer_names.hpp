#ifndef ITB_INSTRUCTIONS_LAYER_NAMES_HPP
#define ITB_INSTRUCTIONS_LAYER_NAMES_HPP

/// @file
/// The names of the plate layers in the pictures and pages of the instructions (`instruction_parts.layer_label`,
/// `layer_name`): the stand's layers are "Base layer", the figure's are counted from its first layer.

#include <string>

#include "itb/core/model.hpp"

namespace itb::instructions {

/// Python's `layer_label`: "Base layer 1 / 2" for a layer of the stand, then "Layer 1 / n" counted from the figure's
/// first layer.
/// @param model the model: its base layers and its number of layers
/// @param layer the plate layer (model z)
/// @return the label
[[nodiscard]] std::string layer_label(const LegoModel& model, int layer);

/// Python's `layer_name`: the label without " / total" ("Layer 10", "Base layer 2"), the heading of a page.
/// @param model the model: its base layers
/// @param layer the plate layer (model z)
/// @return the name
[[nodiscard]] std::string layer_name(const LegoModel& model, int layer);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_LAYER_NAMES_HPP
