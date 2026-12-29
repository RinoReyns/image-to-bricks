#include "itb/instructions/layer_names.hpp"

#include <format>
#include <string>
#include <string_view>

#include "itb/core/model.hpp"

namespace itb::instructions {

namespace {

constexpr std::string_view TOTAL_SEPARATOR = " / ";

}  // namespace

std::string layer_label(const LegoModel& model, int layer) {
    if (layer < model.base_layers) {
        return std::format("Base layer {}{}{}", layer + 1, TOTAL_SEPARATOR, model.base_layers);
    }
    const auto layer_count = static_cast<int>(model.grid.shape().layers);
    return std::format("Layer {}{}{}", layer - model.base_layers + 1, TOTAL_SEPARATOR, layer_count - model.base_layers);
}

std::string layer_name(const LegoModel& model, int layer) {
    std::string label = layer_label(model, layer);
    label.resize(label.find(TOTAL_SEPARATOR));
    return label;
}

}  // namespace itb::instructions
