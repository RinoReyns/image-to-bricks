#include "itb/packing/accents.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "itb/core/consts.hpp"
#include "itb/core/front_stud.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/piece_cells.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/packing/accent_merge.hpp"

namespace {

using itb::PlacedBrick;

constexpr int RED = 2;
constexpr int BLUE = 4;
constexpr int PEARL_GOLD = 18;
constexpr int PLATE = 1;
constexpr itb::GridShape SHAPE{.layers = 3, .rows = 4, .columns = 4};

/// A one-plate rectangle.
/// @param piece its position, size and colour (its height is set to one plate).
/// @return the piece.
PlacedBrick plate(PlacedBrick piece) {
    piece.h_plates = PLATE;
    return piece;
}

/// Tests every cell as inside the accent's box.
/// @return true.
bool everywhere(const itb::packing::ModelCell& /*cell*/) {
    return true;
}

/// Tests every cell as outside the accent's box.
/// @return false.
bool nowhere(const itb::packing::ModelCell& /*cell*/) {
    return false;
}

/// A grid with one filled cell.
/// @param filled the cell.
/// @return the grid.
itb::Grid3D<std::uint8_t> grid_with(const itb::GridIndex& filled) {
    std::vector<std::uint8_t> cells(SHAPE.layers * SHAPE.rows * SHAPE.columns, 0);
    cells.at(itb::ravel_index(filled, SHAPE)) = 1;
    return {SHAPE, std::move(cells)};
}

/// An accent over the whole grid.
/// @param width its width.
/// @param depth its depth.
/// @param note its note.
/// @param only_colour the only colour that takes it, if any.
/// @return the accent.
itb::AccentOption whole_grid_accent(int width, int depth, std::string note, std::optional<int> only_colour) {
    return {
        .box = {.z = {.start = 0, .stop = 3}, .y = {.start = 0, .stop = 4}, .x = {.start = 0, .stop = 4}},
        .colour_id = PEARL_GOLD,
        .width_studs = width,
        .depth_studs = depth,
        .note = std::move(note),
        .only_colour_id = only_colour,
    };
}

TEST(FrontStud, TheStudNearestEachFrontAndWhetherThePieceLiesAcross) {
    const PlacedBrick wide = plate({.x = 1, .y = 2, .z = 0, .w = 3, .d = 1, .colour = RED});
    EXPECT_EQ(itb::front_stud(wide, "-y"), (itb::FrontStud{.stud = {.x = 1, .y = 2}, .lies_across = true}));
    EXPECT_EQ(itb::front_stud(wide, "+x"), (itb::FrontStud{.stud = {.x = 3, .y = 2}, .lies_across = false}));
    const PlacedBrick deep = plate({.x = 1, .y = 2, .z = 0, .w = 1, .d = 2, .colour = RED});
    EXPECT_EQ(itb::front_stud(deep, "+y"), (itb::FrontStud{.stud = {.x = 1, .y = 3}, .lies_across = false}));
    EXPECT_EQ(itb::front_stud(deep, "-x"), (itb::FrontStud{.stud = {.x = 1, .y = 2}, .lies_across = true}));
    EXPECT_EQ(itb::front_stud(deep, std::nullopt), (itb::FrontStud{.stud = {.x = 1, .y = 2}, .lies_across = false}));
}

TEST(FrontStud, ThePlateOriginIsTheCornerOfTheBaseOrOfTheFigureSeenFromAbove) {
    const itb::Grid3D<std::uint8_t> grid = grid_with({.z = 2, .y = 1, .x = 3});
    EXPECT_EQ(itb::plate_origin(grid, 0), (itb::Stud{.x = 3, .y = 1}));
    EXPECT_EQ(itb::plate_origin(grid, 1), (itb::Stud{.x = 0, .y = 0}));
}

/// The plates of the merge tests: three red ones filling a 2x2 footprint at layer 1 and a blue one beside them.
/// @return the plates.
std::vector<PlacedBrick> mergeable_plates() {
    return {
        plate({.x = 0, .y = 0, .z = 1, .w = 1, .d = 1, .colour = RED}),
        plate({.x = 1, .y = 0, .z = 1, .w = 1, .d = 1, .colour = RED}),
        plate({.x = 0, .y = 1, .z = 1, .w = 2, .d = 1, .colour = RED}),
        plate({.x = 2, .y = 0, .z = 1, .w = 1, .d = 1, .colour = BLUE}),
    };
}

TEST(AccentMerge, SmallerPlatesFillingTheFootprintExactlyAreMerged) {
    const std::vector<PlacedBrick> bricks = mergeable_plates();
    const std::optional<itb::packing::MergedPlate> merge =
        itb::packing::find_mergeable_footprint(bricks, 2, 2, RED, everywhere);
    if (!merge.has_value()) {
        FAIL() << "no merge";
    }
    EXPECT_EQ(merge->plate, plate({.x = 0, .y = 0, .z = 1, .w = 2, .d = 2, .colour = RED}));
    EXPECT_EQ(merge->replaced, (std::vector<PlacedBrick>{bricks.at(0), bricks.at(1), bricks.at(2)}));
    std::vector<PlacedBrick> merged = bricks;
    itb::packing::apply_merge(merged, *merge, nullptr);
    EXPECT_EQ(merged, (std::vector<PlacedBrick>{bricks.at(3), merge->plate}));
}

TEST(AccentMerge, NoMergeOutsideTheBox) {
    EXPECT_FALSE(itb::packing::find_mergeable_footprint(mergeable_plates(), 2, 2, RED, nowhere));
}

TEST(AccentMerge, APlateStickingOutOfTheFootprintStopsTheMerge) {
    const std::vector<PlacedBrick> bricks{
        plate({.x = 0, .y = 0, .z = 0, .w = 1, .d = 1, .colour = RED}),
        plate({.x = 1, .y = 0, .z = 0, .w = 2, .d = 1, .colour = RED}),
    };
    EXPECT_FALSE(itb::packing::find_mergeable_footprint(bricks, 2, 1, RED, everywhere));
}

TEST(Accents, TheHighestPlateOfTheSizeTakesTheAccentAndItsNote) {
    itb::LegoModel model{
        .grid = grid_with({.z = 0, .y = 0, .x = 0}),
        .bricks =
            {
                plate({.x = 0, .y = 0, .z = 0, .w = 1, .d = 2, .colour = RED}),
                plate({.x = 2, .y = 1, .z = 2, .w = 2, .d = 1, .colour = BLUE}),
            },
        .base_layers = 0,
        .base_colour = std::nullopt,
        .base_margin = 0,
        .accents = {},
        .front = "-y",
    };
    const std::vector<std::string> lines =
        itb::packing::apply_accents(model, {whole_grid_accent(1, 2, "eye at {front_stud}", std::nullopt)}, nullptr);
    EXPECT_EQ(model.bricks.at(1).colour, PEARL_GOLD);
    ASSERT_EQ(model.accents.size(), 1U);
    EXPECT_EQ(model.accents.at(0),
              (itb::Accent{.z = 2,
                           .y = 1,
                           .x = 2,
                           .text = "Pearl Gold plate 1x2 (eye at stud nearest the front (x=2, y=1) - or its "
                                   "neighbour, the plate lies across the front)"}));
    ASSERT_EQ(lines.size(), 1U);
    // Python prints the size asked for, even when the plate lies the other way (2 x 1 here).
    EXPECT_TRUE(lines.at(0).starts_with("Accent: layer 3, stud (2, 1) in the figure grid, ")) << lines.at(0);
    EXPECT_TRUE(lines.at(0).ends_with(": " + itb::colour_label(BLUE) + " plate 1x2 -> " + model.accents.at(0).text))
        << lines.at(0);
}

/// A model and stock after the accents of the merge scene: two red 1x1 plates, a 3x3 accent no plate takes and a 2x1
/// Pearl Gold accent the two plates are merged for (two owned as specials).
struct MergeScene {
    itb::LegoModel model;  ///< The model.
    itb::Stock stock;      ///< The ledger.
};

/// Builds the merge scene and applies its accents.
/// @return the scene.
MergeScene merge_scene() {
    MergeScene scene{
        .model =
            {
                .grid = grid_with({.z = 0, .y = 0, .x = 0}),
                .bricks =
                    {
                        plate({.x = 0, .y = 0, .z = 0, .w = 1, .d = 1, .colour = RED}),
                        plate({.x = 1, .y = 0, .z = 0, .w = 1, .d = 1, .colour = RED}),
                    },
                .base_layers = 0,
                .base_colour = std::nullopt,
                .base_margin = 0,
                .accents = {},
                .front = std::nullopt,
            },
        .stock = {},
    };
    for (const PlacedBrick& brick : scene.model.bricks) {
        itb::take_brick(scene.stock, brick);
    }
    scene.stock.specials.add(
        {.height_plates = PLATE, .width_studs = 1, .depth_studs = 2, .colour_id = PEARL_GOLD, .shape = ""}, 2);
    itb::packing::apply_accents(
        scene.model, {whole_grid_accent(3, 3, "", RED), whole_grid_accent(2, 1, "{front_stud}", RED)}, &scene.stock);
    return scene;
}

TEST(Accents, WithoutAPlateOfTheColourSmallerOnesAreMergedOrNothingChanges) {
    const MergeScene scene = merge_scene();
    EXPECT_EQ(scene.model.bricks,
              (std::vector<PlacedBrick>{plate({.x = 0, .y = 0, .z = 0, .w = 2, .d = 1, .colour = PEARL_GOLD})}));
    ASSERT_EQ(scene.model.accents.size(), 1U);
    EXPECT_EQ(scene.model.accents.at(0).text, "Pearl Gold plate 2x1 (stud nearest the front (give --front))");
}

TEST(Accents, TheMergeFollowsTheLedgerAndCountsTheOwnedSpecial) {
    const MergeScene scene = merge_scene();
    EXPECT_EQ(scene.stock.used.count(itb::make_key(PLATE, 1, 1, RED)), 0);
    EXPECT_EQ(scene.stock.used.count(itb::make_key(PLATE, 2, 1, PEARL_GOLD)), 1);
    EXPECT_EQ(scene.stock.have.count(itb::make_key(PLATE, 2, 1, PEARL_GOLD)), 2);
}

}  // namespace
