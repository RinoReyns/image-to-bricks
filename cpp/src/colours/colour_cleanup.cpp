#include "itb/colours/colour_cleanup.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "cell_masks.hpp"
#include "itb/colours/fill_from_nearest.hpp"
#include "itb/colours/palette_lab.hpp"
#include "itb/core/consts.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/numeric/colour/opencv_lab.hpp"
#include "itb/numeric/label.hpp"
#include "itb/numeric/structure.hpp"

namespace itb::colours {
namespace {

void require_same_shape(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& surface,
                        const Grid3D<std::uint8_t>& locked) {
    if (lego.shape() != surface.shape() || lego.shape() != locked.shape()) {
        throw Error("the colour clean-up needs colours, surface and locked cells of one shape");
    }
}

/// The share of the listed cells for which `is_counted` holds, as numpy's `mask[cells].mean()` gives it.
template <typename Predicate>
double share_of(std::span<const GridIndex> cells, Predicate is_counted) {
    std::size_t counted = 0;
    for (const GridIndex& cell : cells) {
        counted += is_counted(cell) ? 1U : 0U;
    }
    return static_cast<double>(counted) / static_cast<double>(cells.size());
}

bool has_cell_in(const Grid3D<std::uint8_t>& mask, std::span<const GridIndex> cells) {
    return std::ranges::any_of(cells, [&mask](const GridIndex& cell) { return is_set(mask, cell); });
}

// despeckle --------------------------------------------------------------------------------------------------------

/// The surface cells, locked cells and current colours of one layer that despeckle works on.
struct DespeckleLayer {
    Grid3D<std::uint8_t> surface;  ///< 1 for a surface cell (a grid of one layer)
    Grid3D<std::uint8_t> locked;   ///< 1 for a locked cell (a grid of one layer)
    std::size_t z{0};              ///< the layer in the whole grid
};

/// Python's `_layer_patches`: the same-colour 4-connected surface patches of one layer, colour by colour (ascending),
/// each in scipy's order; the cells of each patch in C order (layer 0 of a one-layer grid).
std::vector<std::vector<GridIndex>> layer_patches(const Grid3D<std::uint8_t>& colours,
                                                  const Grid3D<std::uint8_t>& surface) {
    std::vector<std::vector<GridIndex>> patches;
    for (const std::uint8_t colour : colours_at(colours, set_cells(surface))) {
        const numeric::LabelledRegions regions =
            numeric::label(cells_of_colour(colours, colour, surface), numeric::cross_structure_2d());
        for (std::vector<GridIndex>& patch : cells_by_region(regions)) {
            patches.push_back(std::move(patch));
        }
    }
    return patches;
}

/// Python's `_lone_patch_colour`: the most common colour of the surface cells around a patch in its layer, or none
/// when the patch is not lone.
std::optional<std::uint8_t> lone_patch_colour(const Grid3D<std::uint8_t>& colours, const DespeckleLayer& layer,
                                              std::span<const GridIndex> patch) {
    if (has_cell_in(layer.locked, patch)) {
        return std::nullopt;
    }
    const Grid3D<std::uint8_t> ring =
        mask_and_not(mask_and(dilated_cells(colours.shape(), patch, numeric::cross_structure_2d()), layer.surface),
                     mask_of_cells(colours.shape(), patch));
    const std::uint8_t own = colours.at(patch.front());
    std::vector<std::uint8_t> around;
    for (const GridIndex& cell : set_cells(ring)) {
        around.push_back(colours.at(cell));
    }
    if (around.size() < MIN_LONE_PATCH_NEIGHBOURS || std::ranges::find(around, own) != around.end()) {
        return std::nullopt;
    }
    return most_common_first_seen(around).colour;
}

/// One pass of despeckle over one layer; returns the cells recoloured.
std::size_t despeckle_layer(EditableGrid& colours, const DespeckleLayer& layer, int max_cells) {
    std::size_t changed = 0;
    for (const std::vector<GridIndex>& patch : layer_patches(colours.layer(layer.z), layer.surface)) {
        if (std::cmp_greater(patch.size(), max_cells)) {
            continue;
        }
        const std::optional<std::uint8_t> colour = lone_patch_colour(colours.layer(layer.z), layer, patch);
        if (colour.has_value()) {
            colours.set_all(moved_to_layer(patch, layer.z), *colour);
            changed += patch.size();
        }
    }
    return changed;
}

// neutral and dark enclaves ----------------------------------------------------------------------------------------

/// The Lab chroma of a palette colour as Python computes it: float32 `np.hypot` of a* and b*.
float palette_chroma(const PaletteMatcher& palette, const Rgb& rgb) {
    const numeric::LabFloat lab = palette.rgb_to_lab({
        static_cast<float>(rgb.red),
        static_cast<float>(rgb.green),
        static_cast<float>(rgb.blue),
    });
    return std::hypot(lab.green_red, lab.blue_yellow);
}

/// The palette ids split by chroma: neutral (not Black) and colourful, each in palette order.
struct ChromaGroups {
    std::vector<int> neutral;    ///< chroma below NEUTRAL_CHROMA, Black left out
    std::vector<int> colourful;  ///< chroma NEUTRAL_CHROMA or more
};

ChromaGroups split_by_chroma(const PaletteMatcher& palette) {
    ChromaGroups groups;
    for (const PaletteColour& colour : PALETTE) {
        if (palette_chroma(palette, colour.rgb) >= NEUTRAL_CHROMA) {
            groups.colourful.push_back(colour.id);
        } else if (colour.id != BLACK_COLOUR_ID) {
            groups.neutral.push_back(colour.id);
        }
    }
    return groups;
}

/// The masks that judge neutral enclaves.
struct EnclaveMasks {
    Grid3D<std::uint8_t> surface;    ///< 1 for a surface cell
    Grid3D<std::uint8_t> locked;     ///< 1 for a locked cell
    Grid3D<std::uint8_t> colourful;  ///< 1 for a surface cell of a colourful palette colour
};

/// Whether a neutral region is enclosed by colour: no locked cell, and a surface border of at least
/// ENCLAVE_BORDER_SHARE colourful cells.
bool is_neutral_enclave(std::span<const GridIndex> region, const EnclaveMasks& masks) {
    const GridShape& shape = masks.surface.shape();
    const std::vector<GridIndex> border =
        set_cells(mask_and_not(mask_and(dilated_cells(shape, region, numeric::cube_structure_3d()), masks.surface),
                               mask_of_cells(shape, region)));
    if (has_cell_in(masks.locked, region) || border.empty()) {
        return false;
    }
    return share_of(border, [&masks](const GridIndex& cell) { return is_set(masks.colourful, cell); }) >=
           ENCLAVE_BORDER_SHARE;
}

/// The cells of the neutral enclaves of one colour.
std::vector<GridIndex> enclave_cells(const Grid3D<std::uint8_t>& lego, int colour, const EnclaveMasks& masks) {
    const numeric::LabelledRegions regions =
        numeric::label(cells_of_colour(lego, colour, masks.surface), numeric::cube_structure_3d());
    std::vector<GridIndex> cells;
    for (const std::vector<GridIndex>& region : cells_by_region(regions)) {
        if (is_neutral_enclave(region, masks)) {
            cells.insert(cells.end(), region.begin(), region.end());
        }
    }
    return cells;
}

/// The surface cells of one colour other than Black, and what judges them.
struct DarkEnclaveSearch {
    const Grid3D<std::uint8_t>* lego{nullptr};                         ///< palette id per cell
    const Grid3D<std::uint8_t>* surface{nullptr};                      ///< 1 for a surface cell
    const Grid3D<std::uint8_t>* locked{nullptr};                       ///< 1 for a locked cell
    const std::optional<Grid3D<std::uint8_t>>* hand_painted{nullptr};  ///< 1 for a painted or accent cell
    int max_cells{0};                                                  ///< the largest region made Black
};

/// Whether a small region becomes Black: no painted face neighbour, no locked cell, and a border (surface face
/// neighbours, not locked) of at least DARK_ENCLAVE_BORDER_SHARE Black cells.
bool is_dark_enclave(std::span<const GridIndex> region, const DarkEnclaveSearch& search) {
    const GridShape& shape = search.lego->shape();
    const Grid3D<std::uint8_t> around =
        mask_and_not(dilated_cells(shape, region, numeric::face_structure_3d()), mask_of_cells(shape, region));
    if (search.hand_painted->has_value() && has_set_cell(mask_and(around, search.hand_painted->value()))) {
        return false;
    }
    const std::vector<GridIndex> border = set_cells(mask_and_not(mask_and(around, *search.surface), *search.locked));
    if (has_cell_in(*search.locked, region) || border.empty()) {
        return false;
    }
    return share_of(border, [&search](const GridIndex& cell) { return search.lego->at(cell) == BLACK_COLOUR_ID; }) >=
           DARK_ENCLAVE_BORDER_SHARE;
}

/// Makes the dark enclaves of one colour Black; returns the cells changed.
std::size_t blacken_enclaves(EditableGrid& colours, std::uint8_t colour, const DarkEnclaveSearch& search) {
    const numeric::LabelledRegions regions =
        numeric::label(cells_of_colour(*search.lego, colour, *search.surface), numeric::face_structure_3d());
    std::size_t changed = 0;
    for (const std::vector<GridIndex>& region : cells_by_region(regions)) {
        if (std::cmp_less_equal(region.size(), search.max_cells) && is_dark_enclave(region, search)) {
            colours.set_all(region, BLACK_COLOUR_ID);
            changed += region.size();
        }
    }
    return changed;
}

/// One despeckle pass over every layer; returns the cells recoloured.
std::size_t despeckle_pass(EditableGrid& colours, const Grid3D<std::uint8_t>& surface,
                           const Grid3D<std::uint8_t>& locked, int max_cells) {
    std::size_t changed = 0;
    for (std::size_t z = 0; z < colours.shape().layers; ++z) {
        const DespeckleLayer layer{.surface = layer_of(surface, z), .locked = layer_of(locked, z), .z = z};
        if (has_set_cell(layer.surface)) {
            changed += despeckle_layer(colours, layer, max_cells);
        }
    }
    return changed;
}

}  // namespace

RecolouredCells despeckle(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& surface,
                          const Grid3D<std::uint8_t>& locked, int max_cells) {
    require_same_shape(lego, surface, locked);
    EditableGrid colours(lego);
    std::size_t changed = 0;
    for (int pass = 0; pass < DESPECKLE_PASSES; ++pass) {
        const std::size_t changed_in_pass = despeckle_pass(colours, surface, locked, max_cells);
        changed += changed_in_pass;
        if (changed_in_pass == 0) {
            break;
        }
    }
    return {.colours = colours.grid(), .changed_cells = changed};
}

RecolouredCells neutral_enclaves(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& surface,
                                 const Grid3D<std::uint8_t>& locked, const PaletteMatcher& palette) {
    require_same_shape(lego, surface, locked);
    const ChromaGroups groups = split_by_chroma(palette);
    const EnclaveMasks masks{
        .surface = surface,
        .locked = locked,
        .colourful = mask_and(cells_of_colours(lego, groups.colourful), surface),
    };
    std::vector<GridIndex> targets;
    for (const int colour : groups.neutral) {
        const std::vector<GridIndex> cells = enclave_cells(lego, colour, masks);
        targets.insert(targets.end(), cells.begin(), cells.end());
    }
    const Grid3D<std::uint8_t> target_mask = mask_of_cells(lego.shape(), targets);
    return {
        .colours = fill_from_nearest(lego, masks.colourful, target_mask),
        .changed_cells = count_set(target_mask),
    };
}

RecolouredCells dark_enclaves(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& surface,
                              const Grid3D<std::uint8_t>& locked, int max_cells,
                              const std::optional<Grid3D<std::uint8_t>>& hand_painted) {
    require_same_shape(lego, surface, locked);
    if (hand_painted.has_value() && hand_painted->shape() != lego.shape()) {
        throw Error("dark_enclaves needs painted cells of the shape of the colours");
    }
    const DarkEnclaveSearch search{
        .lego = &lego,
        .surface = &surface,
        .locked = &locked,
        .hand_painted = &hand_painted,
        .max_cells = max_cells,
    };
    EditableGrid colours(lego);
    std::size_t changed = 0;
    for (const std::uint8_t colour : colours_at(lego, set_cells(surface))) {
        if (colour != BLACK_COLOUR_ID) {
            changed += blacken_enclaves(colours, colour, search);
        }
    }
    return {.colours = colours.grid(), .changed_cells = changed};
}

}  // namespace itb::colours
