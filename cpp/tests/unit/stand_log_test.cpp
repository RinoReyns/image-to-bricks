// The console lines of the stand (itb/base/stand_log.hpp); the expected texts are Python's (stand.py,
// base_pieces.py) for the same values.

#include "itb/base/stand_log.hpp"

#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "itb/base/base_fill.hpp"
#include "itb/core/consts.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"

namespace {

int colour_id(const char* name) {
    return itb::find_colour_id(name).value_or(0);
}

itb::PlacedBrick plate_of(int colour) {
    return {.x = 0, .y = 0, .z = 0, .w = 2, .d = 1, .h_plates = 1, .colour = colour, .notch = itb::NO_NOTCH};
}

TEST(StandLog, TheAutomaticMarginWarnsWhenTheModelStillTips) {
    itb::BaseOptions base;
    base.min_tip_angle_degrees = 15.0;
    EXPECT_EQ(itb::base::automatic_margin_line({.margin_studs = 2, .is_stable = true}, base),
              "Base margin (auto): 2 studs");
    EXPECT_EQ(itb::base::automatic_margin_line({.margin_studs = 6, .is_stable = false}, base),
              "Base margin (auto): 6 studs - WARNING: the tip angle is still below 15 deg at the maximum margin; use a "
              "wider --base-from-layers or a taller base");
}

TEST(StandLog, TheBaseFillListsEveryLayerAndTheSavedPieces) {
    const int green = colour_id("Green");
    const int white = colour_id("White");
    const std::vector<itb::base::LayerRefill> refills{
        {
            .layer = 0,
            .removed = {plate_of(green), plate_of(green)},
            .added = {plate_of(white), plate_of(green), plate_of(white)},
            .to_buy_before = 20,
            .to_buy_after = 17,
        },
    };
    const std::string summary =
        "Base fill: 3 fewer piece(s) to buy, base re-tiled with spare owned pieces in 1 layer(s) (visible: Green, "
        "White; hidden: any)";
    const std::vector<std::string> expected{
        "  base layer 1: 2 short piece(s) -> 3 (Green 1, White 2); pieces to buy 20 -> 17",
        summary,
    };
    EXPECT_EQ(itb::base::base_fill_lines(refills, {green, white}), expected);
}

}  // namespace
