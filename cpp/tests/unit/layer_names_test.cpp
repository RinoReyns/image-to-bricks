#include "itb/instructions/layer_names.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"

namespace {

/// Four plate layers, the lowest two of them the stand.
itb::LegoModel model_on_a_stand_of_two_layers() {
    return {
        .grid = itb::Grid3D<std::uint8_t>({.layers = 4, .rows = 1, .columns = 1}, {1, 1, 1, 1}),
        .bricks = {},
        .base_layers = 2,
        .base_colour = std::nullopt,
        .base_margin = 0,
        .accents = {},
        .front = std::nullopt,
    };
}

template <typename NameOfLayer>
std::vector<std::string> names_of_four_layers(const NameOfLayer& name_of_layer) {
    const itb::LegoModel model = model_on_a_stand_of_two_layers();
    std::vector<std::string> names;
    names.reserve(4);
    for (int layer = 0; layer < 4; ++layer) {
        names.push_back(name_of_layer(model, layer));
    }
    return names;
}

// Python: [layer_label(model, z) for z in range(4)] with base_layers = 2
TEST(LayerLabel, TheStandIsCountedApartFromTheFigure) {
    EXPECT_EQ(names_of_four_layers(itb::instructions::layer_label),
              (std::vector<std::string>{"Base layer 1 / 2", "Base layer 2 / 2", "Layer 1 / 2", "Layer 2 / 2"}));
}

TEST(LayerName, IsTheLabelWithoutTheTotal) {
    EXPECT_EQ(names_of_four_layers(itb::instructions::layer_name),
              (std::vector<std::string>{"Base layer 1", "Base layer 2", "Layer 1", "Layer 2"}));
}

}  // namespace
