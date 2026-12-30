#include "itb/instructions/scene_cells.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/instructions/iso_render.hpp"
#include "itb/instructions/rgb_image.hpp"

namespace {

using itb::GridShape;
using itb::PlacedBrick;
using itb::instructions::Rgb;

constexpr GridShape SHAPE{.layers = 2, .rows = 2, .columns = 3};
constexpr Rgb BLUE{.red = 0, .green = 85, .blue = 191};
constexpr Rgb RED{.red = 201, .green = 26, .blue = 9};
constexpr Rgb NONE{.red = 0, .green = 0, .blue = 0};

/// Python: a blue 2 x 2 L plate without its corner (x + 1, y + 1) and a red 2 x 1 brick of two plates over its
/// right column, in a grid of 2 x 2 x 3 cells.
std::vector<PlacedBrick> l_plate_and_brick() {
    return {
        {.x = 0, .y = 0, .z = 0, .w = 2, .d = 2, .h_plates = 1, .colour = 4, .notch = 3},
        {.x = 1, .y = 0, .z = 0, .w = 2, .d = 1, .h_plates = 2, .colour = 2},
    };
}

TEST(CellsCoveredByPieces, AnLPieceLeavesItsNotchEmpty) {
    const std::vector<std::size_t> both{0, 1};
    const auto covered = itb::instructions::cells_covered_by_pieces(l_plate_and_brick(), both, SHAPE);
    EXPECT_EQ(std::vector<std::uint8_t>(covered.values().begin(), covered.values().end()),
              (std::vector<std::uint8_t>{1, 1, 1, 1, 0, 0, 0, 1, 1, 0, 0, 0}));
}

TEST(CellsColouredByPieces, ALaterPiecePaintsOverAnEarlierOneAndEmptyCellsAreBlack) {
    const std::vector<std::size_t> both{0, 1};
    EXPECT_EQ(itb::instructions::cells_coloured_by_pieces(l_plate_and_brick(), both, SHAPE),
              (std::vector<Rgb>{BLUE, RED, RED, BLUE, NONE, NONE, NONE, RED, RED, NONE, NONE, NONE}));
}

TEST(PieceNumbersByCell, APieceIsNumberedByItsPositionInTheGivenList) {
    const std::vector<std::size_t> brick_first{1, 0};
    const auto numbers = itb::instructions::piece_numbers_by_cell(l_plate_and_brick(), brick_first, SHAPE);
    EXPECT_EQ(std::vector<std::int32_t>(numbers.values().begin(), numbers.values().end()),
              (std::vector<std::int32_t>{2, 2, 1, 2, 0, 0, 0, 1, 1, 0, 0, 0}));
}

TEST(CellsCoveredByPieces, APieceOutsideTheGridIsAnError) {
    const std::vector<std::size_t> both{0, 1};
    const GridShape too_narrow{.layers = 2, .rows = 2, .columns = 2};
    EXPECT_THROW((void)itb::instructions::cells_covered_by_pieces(l_plate_and_brick(), both, too_narrow), itb::Error);
}

TEST(AllPieces, NamesEveryPieceInOrder) {
    EXPECT_EQ(itb::instructions::all_pieces(3), (std::vector<std::size_t>{0, 1, 2}));
}

// numpy: (np.array([0, 1, 100, 200, 254, 255], np.uint8).astype(np.float32) * 0.45 + 255 * 0.55).astype(np.uint8)
TEST(FadedInSinglePrecision, FadesAsNumpysSinglePrecisionArithmetic) {
    const std::vector<std::uint8_t> channels{0, 1, 100, 200, 254, 255};
    std::vector<std::uint8_t> faded;
    faded.reserve(channels.size());
    for (const std::uint8_t channel : channels) {
        faded.push_back(itb::instructions::faded_in_single_precision({.red = channel, .green = 0, .blue = 255},
                                                                     itb::instructions::EARLIER_LAYERS_FADE)
                            .red);
    }
    EXPECT_EQ(faded, (std::vector<std::uint8_t>{140, 140, 185, 230, 254, 255}));
}

itb::instructions::VoxelScene numbered_scene() {
    std::vector<std::uint8_t> filled(12, 0);
    std::vector<Rgb> colours(12, NONE);
    std::vector<std::int32_t> numbers(12, 0);
    for (std::size_t offset = 0; offset < filled.size(); ++offset) {
        filled.at(offset) = static_cast<std::uint8_t>(offset % 2);
        colours.at(offset) = {.red = static_cast<std::uint8_t>(offset), .green = 0, .blue = 0};
        numbers.at(offset) = static_cast<std::int32_t>(offset);
    }
    return {.filled = {SHAPE, filled}, .colours = colours, .piece_ids = itb::Grid3D<std::int32_t>(SHAPE, numbers)};
}

TEST(CutScene, KeepsTheCellsColoursAndNumbersOfTheCut) {
    const itb::instructions::VoxelScene cut = itb::instructions::cut_scene(
        numbered_scene(), {.first_layer = 1, .end_layer = 2, .region = {.x0 = 1, .x1 = 3, .y0 = 1, .y1 = 2}});
    EXPECT_EQ(cut.filled.shape(), (GridShape{.layers = 1, .rows = 1, .columns = 2}));
    EXPECT_EQ(cut.colours, (std::vector<Rgb>{{.red = 10, .green = 0, .blue = 0}, {.red = 11, .green = 0, .blue = 0}}));
    EXPECT_EQ(cut.piece_ids, std::optional<itb::Grid3D<std::int32_t>>(
                                 itb::Grid3D<std::int32_t>({.layers = 1, .rows = 1, .columns = 2}, {10, 11})));
}

TEST(CutScene, ACutOutsideTheSceneIsAnError) {
    EXPECT_THROW(
        (void)itb::instructions::cut_scene(
            numbered_scene(), {.first_layer = 0, .end_layer = 3, .region = {.x0 = 0, .x1 = 3, .y0 = 0, .y1 = 2}}),
        itb::Error);
}

}  // namespace
