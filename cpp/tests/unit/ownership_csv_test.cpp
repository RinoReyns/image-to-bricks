#include "itb/instructions/ownership_csv.hpp"

#include <gtest/gtest.h>

#include <string>
#include <string_view>
#include <vector>

#include "itb/analysis/owned_layers.hpp"
#include "itb/core/model.hpp"
#include "report_scene.hpp"

namespace {

constexpr std::string_view EXPECTED_SCENE_OWNERSHIP =
    "layer,pieces,owned,to_buy,complete,buildable_from_bottom\r\n"
    "\"Base, studs\",2,1,1,no,no\r\n"
    "Layer 2,8,4,4,no,no\r\n"
    "Layer 3,1,0,1,no,no\r\n"
    "Layer 4,2,1,1,no,no\r\n";

/// The layer names of the test: the base has a comma in its name, so that the file has to quote it.
/// @param layer the plate layer.
/// @return the name.
std::string layer_name(int layer) {
    return layer == 0 ? "Base, studs" : "Layer " + std::to_string(layer + 1);
}

TEST(OwnershipCsv, TheSceneGivesTheTextPythonWrote) {
    const std::vector<itb::PlacedBrick> bricks = itb::tests::scene_bricks();
    const std::vector<bool> is_owned = itb::analysis::allocate_owned_pieces(bricks, itb::tests::scene_stock());
    const std::vector<itb::analysis::LayerOwnership> layers = itb::analysis::ownership_by_layer(bricks, is_owned);
    EXPECT_EQ(itb::instructions::ownership_csv_text(layers, layer_name), EXPECTED_SCENE_OWNERSHIP);
}

TEST(OwnershipCsv, AFullyOwnedBuildIsCompleteFromTheBottom) {
    const std::vector<itb::analysis::LayerOwnership> layers{
        {.layer = 0, .owned_pieces = 2, .pieces_to_buy = 0, .to_buy_by_piece = {}},
        {.layer = 1, .owned_pieces = 1, .pieces_to_buy = 0, .to_buy_by_piece = {}},
    };
    const std::string_view expected =
        "layer,pieces,owned,to_buy,complete,buildable_from_bottom\r\n"
        "\"Base, studs\",2,2,0,yes,yes\r\n"
        "Layer 2,1,1,0,yes,yes\r\n";
    EXPECT_EQ(itb::instructions::ownership_csv_text(layers, layer_name), expected);
}

}  // namespace
