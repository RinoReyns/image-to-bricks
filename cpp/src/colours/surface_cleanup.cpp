#include "itb/colours/surface_cleanup.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "cell_masks.hpp"
#include "itb/colours/colour_cleanup.hpp"
#include "itb/colours/palette_lab.hpp"
#include "itb/core/cell_range.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/log_sink.hpp"
#include "itb/core/options.hpp"
#include "itb/numeric/label.hpp"
#include "itb/numeric/structure.hpp"

namespace itb::colours {
namespace {

/// surface_cleanup.py `FACE_STEPS`: to the 6 face neighbours, in the order smoothing counts them.
constexpr auto FACE_STEPS = std::to_array<numeric::CellOffset>({
    {.z = -1, .y = 0, .x = 0},
    {.z = 1, .y = 0, .x = 0},
    {.z = 0, .y = -1, .x = 0},
    {.z = 0, .y = 1, .x = 0},
    {.z = 0, .y = 0, .x = -1},
    {.z = 0, .y = 0, .x = 1},
});
/// surface_cleanup.py `VOTE_STEPS`: the same steps in the order recolour_from_neighbours votes.
constexpr auto VOTE_STEPS = std::to_array<numeric::CellOffset>({
    {.z = 1, .y = 0, .x = 0},
    {.z = -1, .y = 0, .x = 0},
    {.z = 0, .y = 1, .x = 0},
    {.z = 0, .y = -1, .x = 0},
    {.z = 0, .y = 0, .x = 1},
    {.z = 0, .y = 0, .x = -1},
});

void require_same_shape(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& other) {
    if (lego.shape() != other.shape()) {
        throw Error("the surface clean-up needs grids of one shape");
    }
}

/// Palette ids and the cells that take part in a rule.
struct ColouredCells {
    Grid3D<std::uint8_t> lego;   ///< palette id per cell
    Grid3D<std::uint8_t> cells;  ///< 1 for a cell that takes part
};

/// The colours of the face neighbours of a cell that take part, in FACE_STEPS order.
std::vector<std::uint8_t> neighbour_colours(const ColouredCells& grid, const GridIndex& cell) {
    std::vector<std::uint8_t> colours;
    for (const numeric::CellOffset& step : FACE_STEPS) {
        const std::optional<GridIndex> neighbour = numeric::offset_cell(cell, step, grid.lego.shape());
        if (neighbour.has_value() && is_set(grid.cells, *neighbour)) {
            colours.push_back(grid.lego.at(*neighbour));
        }
    }
    return colours;
}

/// One smoothing pass: the new colour of every cell that takes part, read from the given colours.
Grid3D<std::uint8_t> smooth_once(const ColouredCells& grid, int majority) {
    EditableGrid smoothed(grid.lego);
    for (const GridIndex& cell : set_cells(grid.cells)) {
        const std::vector<std::uint8_t> colours = neighbour_colours(grid, cell);
        if (colours.empty()) {
            continue;
        }
        const ColourCount most_common = most_common_first_seen(colours);
        if (most_common.colour != grid.lego.at(cell) && std::cmp_greater_equal(most_common.count, majority)) {
            smoothed.set(cell, most_common.colour);
        }
    }
    return smoothed.grid();
}

/// The colours of the cells of `grid` around a region (26 neighbours), in C order.
std::vector<std::uint8_t> border_colours(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& grid,
                                         std::span<const GridIndex> region) {
    const Grid3D<std::uint8_t> border =
        mask_and_not(mask_and(dilated_cells(lego.shape(), region, numeric::cube_structure_3d()), grid),
                     mask_of_cells(lego.shape(), region));
    std::vector<std::uint8_t> colours;
    for (const GridIndex& cell : set_cells(border)) {
        colours.push_back(lego.at(cell));
    }
    return colours;
}

/// What makes a region small.
struct SmallRegions {
    numeric::Structure structure;  ///< how its cells join
    int min_region_size{0};        ///< the smallest region that stays
};

/// Gives a region the most common colour around it (lowest id on a tie), when it has a border.
void absorb_region(EditableGrid& absorbed, const ColouredCells& grid, std::span<const GridIndex> region) {
    const std::vector<std::uint8_t> around = border_colours(grid.lego, grid.cells, region);
    if (!around.empty()) {
        absorbed.set_all(region, most_common_lowest(around));
    }
}

/// Absorbs the small regions of one colour into `absorbed`, every decision read from the given colours.
void absorb_regions_of_colour(EditableGrid& absorbed, const ColouredCells& grid, std::uint8_t colour,
                              const SmallRegions& limits) {
    const numeric::LabelledRegions regions =
        numeric::label(cells_of_colour(grid.lego, colour, grid.cells), limits.structure);
    for (const std::vector<GridIndex>& region : cells_by_region(regions)) {
        if (std::cmp_less(region.size(), limits.min_region_size)) {
            absorb_region(absorbed, grid, region);
        }
    }
}

/// The grids recolour_from_neighbours reads.
struct VoteGrids {
    ColouredCells valid;        ///< palette ids, and 1 for a cell whose colour may be taken
    Grid3D<std::uint8_t> mask;  ///< 1 for a cell to recolour
};

/// The colour a cell takes from the votes of its neighbours, or none without a vote.
std::optional<std::uint8_t> voted_colour(const VoteGrids& grids, const GridIndex& cell, std::span<const int> avoid) {
    std::vector<std::uint8_t> votes;
    for (const numeric::CellOffset& step : VOTE_STEPS) {
        const std::optional<GridIndex> neighbour = numeric::offset_cell(cell, step, grids.mask.shape());
        if (!neighbour.has_value() || !is_set(grids.valid.cells, *neighbour) || is_set(grids.mask, *neighbour)) {
            continue;
        }
        const std::uint8_t colour = grids.valid.lego.at(*neighbour);
        if (colour != 0 && std::ranges::find(avoid, static_cast<int>(colour)) == avoid.end()) {
            votes.push_back(colour);
        }
    }
    if (votes.empty()) {
        return std::nullopt;
    }
    return most_common_first_seen(votes).colour;
}

void mark_row(EditableGrid& painted, const GridIndex& first, const CellSpan& columns) {
    for (std::size_t x = columns.begin; x < columns.end; ++x) {
        painted.mark({.z = first.z, .y = first.y, .x = x});
    }
}

/// Marks the cells of `grid[box]` (numpy's `painted[box] = True`).
void mark_box(EditableGrid& painted, const Box& box) {
    const GridShape& shape = painted.shape();
    const CellSpan layers = clip_cell_range(box.z, shape.layers);
    const CellSpan rows = clip_cell_range(box.y, shape.rows);
    const CellSpan columns = clip_cell_range(box.x, shape.columns);
    for (std::size_t z = layers.begin; z < layers.end; ++z) {
        for (std::size_t y = rows.begin; y < rows.end; ++y) {
            mark_row(painted, {.z = z, .y = y, .x = 0}, columns);
        }
    }
}

}  // namespace

Grid3D<std::uint8_t> smooth_lego_colours(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& grid,
                                         const Smoothing& smoothing) {
    require_same_shape(lego, grid);
    Grid3D<std::uint8_t> smoothed = lego;
    for (int iteration = 0; iteration < smoothing.iterations; ++iteration) {
        smoothed = smooth_once({.lego = smoothed, .cells = grid}, smoothing.majority);
    }
    return smoothed;
}

Grid3D<std::uint8_t> absorb_small_colour_regions(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& grid,
                                                 int min_region_size, RegionConnectivity connectivity) {
    require_same_shape(lego, grid);
    const SmallRegions limits{
        .structure =
            connectivity == RegionConnectivity::FACE ? numeric::face_structure_3d() : numeric::cube_structure_3d(),
        .min_region_size = min_region_size,
    };
    const ColouredCells original{.lego = lego, .cells = grid};
    EditableGrid absorbed(lego);
    for (const std::uint8_t colour : colours_at(lego, set_cells(grid))) {
        absorb_regions_of_colour(absorbed, original, colour, limits);
    }
    return absorbed.grid();
}

Grid3D<std::uint8_t> recolour_from_neighbours(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& valid,
                                              const Grid3D<std::uint8_t>& mask, std::span<const int> avoid) {
    require_same_shape(lego, valid);
    require_same_shape(lego, mask);
    const VoteGrids grids{.valid = {.lego = lego, .cells = valid}, .mask = mask};
    EditableGrid recoloured(lego);
    for (const GridIndex& cell : set_cells(mask)) {
        const std::optional<std::uint8_t> colour = voted_colour(grids, cell, avoid);
        if (colour.has_value()) {
            recoloured.set(cell, *colour);
        }
    }
    return recoloured.grid();
}

Grid3D<std::uint8_t> apply_colour_aliases(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& grid,
                                          std::span<const ColourAlias> aliases) {
    require_same_shape(lego, grid);
    Grid3D<std::uint8_t> aliased = lego;
    for (const ColourAlias& alias : aliases) {
        EditableGrid changed(aliased);
        changed.set_all(set_cells(cells_of_colour(aliased, alias.matched_colour_id, grid)),
                        static_cast<std::uint8_t>(alias.used_colour_id));
        aliased = changed.grid();
    }
    return aliased;
}

Grid3D<std::uint8_t> hand_painted_mask(const GridShape& shape, const ColourOptions& colour) {
    EditableGrid painted(mask_of_cells(shape, {}));
    for (const Paint& paint : colour.paints) {
        mark_box(painted, paint.box);
    }
    for (const AccentOption& accent : colour.accents) {
        mark_box(painted, accent.box);
    }
    return painted.grid();
}

Grid3D<std::uint8_t> apply_automatic_colour_cleanup(const Grid3D<std::uint8_t>& lego,
                                                    const Grid3D<std::uint8_t>& surface, std::span<const int> trim_ids,
                                                    const ColourOptions& colour, const LogSink& log) {
    require_same_shape(lego, surface);
    if (colour.despeckle_max_cells == 0 && !colour.neutral_enclaves && colour.dark_enclave_max_cells == 0) {
        return lego;
    }
    const Grid3D<std::uint8_t> painted = hand_painted_mask(lego.shape(), colour);
    const Grid3D<std::uint8_t> locked = mask_or(cells_of_colours(lego, trim_ids), painted);
    Grid3D<std::uint8_t> cleaned = lego;
    if (colour.neutral_enclaves) {
        RecolouredCells recoloured = neutral_enclaves(cleaned, surface, locked, PaletteMatcher());
        log(std::format("Colour clean-up: {} cell(s) of grey / white enclosed by colourful cells recoloured",
                        recoloured.changed_cells));
        cleaned = std::move(recoloured.colours);
    }
    if (colour.dark_enclave_max_cells != 0) {
        RecolouredCells recoloured = dark_enclaves(cleaned, surface, locked, colour.dark_enclave_max_cells, painted);
        log(std::format("Colour clean-up: {} cell(s) in regions of <= {} cells inside Black parts made Black",
                        recoloured.changed_cells, colour.dark_enclave_max_cells));
        cleaned = std::move(recoloured.colours);
    }
    if (colour.despeckle_max_cells != 0) {
        RecolouredCells recoloured = despeckle(cleaned, surface, locked, colour.despeckle_max_cells);
        log(std::format("Colour clean-up: {} cell(s) in lone patches of <= {} cells per layer recoloured",
                        recoloured.changed_cells, colour.despeckle_max_cells));
        cleaned = std::move(recoloured.colours);
    }
    return cleaned;
}

}  // namespace itb::colours
