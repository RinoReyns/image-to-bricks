#include "itb/colours/trim_snap.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <optional>
#include <set>
#include <span>
#include <utility>
#include <vector>

#include "cell_masks.hpp"
#include "itb/colours/colour_cleanup.hpp"
#include "itb/colours/fill_from_nearest.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/numeric/label.hpp"
#include "itb/numeric/morphology.hpp"
#include "itb/numeric/structure.hpp"
#include "itb/numeric/unique.hpp"

namespace itb::colours {
namespace {

/// The cells of the build that snapping reads.
struct SnapScene {
    Grid3D<std::uint8_t> lego;     ///< palette id per cell
    Grid3D<std::uint8_t> valid;    ///< 1 for a filled cell
    Grid3D<std::uint8_t> surface;  ///< 1 for a surface cell
};

/// The rings of one trim colour after snapping.
struct SnappedRings {
    Grid3D<std::uint8_t> rings;  ///< 1 for a ring cell
    std::size_t added{0};        ///< rings added
};

/// The 4-connected parts of one layer (a grid of one layer).
numeric::LabelledRegions layer_parts(const Grid3D<std::uint8_t>& valid, std::size_t z) {
    return numeric::label(layer_of(valid, z), numeric::cross_structure_2d());
}

/// The layers that hold a ring cell, lowest first (numpy's `nonzero(rings.any(axis=(1, 2)))`).
std::vector<std::size_t> layers_with_rings(const Grid3D<std::uint8_t>& rings) {
    std::vector<std::size_t> layers;
    for (std::size_t z = 0; z < rings.shape().layers; ++z) {
        if (has_set_cell(layer_of(rings, z))) {
            layers.push_back(z);
        }
    }
    return layers;
}

/// The part numbers of a layer under its ring cells, ascending, without 0 (numpy's `unique(parts[rings])`).
std::set<std::int32_t> ringed_parts(const numeric::LabelledRegions& parts, const Grid3D<std::uint8_t>& layer_rings) {
    std::set<std::int32_t> ringed;
    for (const GridIndex& cell : set_cells(layer_rings)) {
        if (parts.labels.at(cell) > 0) {
            ringed.insert(parts.labels.at(cell));
        }
    }
    return ringed;
}

/// Python's `ringed_part_areas`: the cell counts of the parts of layer z that hold a ring cell.
std::vector<std::int64_t> ringed_part_areas(const Grid3D<std::uint8_t>& valid, std::size_t z,
                                            const Grid3D<std::uint8_t>& rings) {
    const numeric::LabelledRegions parts = layer_parts(valid, z);
    const std::vector<std::int64_t> sizes = numeric::bincount(parts.labels.values());
    std::vector<std::int64_t> areas;
    for (const std::int32_t part : ringed_parts(parts, layer_of(rings, z))) {
        areas.push_back(sizes.at(static_cast<std::size_t>(part)));
    }
    return areas;
}

/// Python's `is_similar_size`.
bool is_similar_size(std::int64_t area, std::span<const std::int64_t> reference_areas, double min_area_ratio) {
    if (min_area_ratio <= 0) {
        return true;
    }
    return std::ranges::any_of(reference_areas, [area, min_area_ratio](std::int64_t reference) {
        return static_cast<double>(std::min(area, reference)) / static_cast<double>(std::max(area, reference)) >=
               min_area_ratio;
    });
}

/// Python's `part_under`: the part of layer z under most of the feature's cells (same y and x; the lowest number of
/// equally many), or an empty layer when none is.
Grid3D<std::uint8_t> part_under(const Grid3D<std::uint8_t>& valid, std::size_t z, std::span<const GridIndex> cells) {
    const numeric::LabelledRegions parts = layer_parts(valid, z);
    std::vector<std::int32_t> under;
    for (const GridIndex& cell : cells) {
        const std::int32_t part = parts.labels.at({.z = 0, .y = cell.y, .x = cell.x});
        if (part > 0) {
            under.push_back(part);
        }
    }
    std::int32_t chosen = 0;
    if (!under.empty()) {
        const std::vector<std::int64_t> counts = numeric::bincount(std::span<const std::int32_t>(under));
        chosen = static_cast<std::int32_t>(std::ranges::max_element(counts) - counts.begin());
    }
    std::vector<std::uint8_t> part_cells;
    part_cells.reserve(parts.labels.values().size());
    for (const std::int32_t part : parts.labels.values()) {
        part_cells.push_back(chosen > 0 && part == chosen ? 1 : 0);
    }
    return {parts.labels.shape(), std::move(part_cells)};
}

/// Python's `is_same_body`: whether the part (in layer z) and the feature are joined by face-connected filled cells
/// inside the layers from the ring layer to the feature.
bool is_same_body(const Grid3D<std::uint8_t>& part, std::size_t z, const Grid3D<std::uint8_t>& valid,
                  std::span<const GridIndex> cells) {
    const auto [lowest_cell, highest_cell] = std::ranges::minmax(cells, {}, &GridIndex::z);
    const std::size_t lowest = std::min(z, lowest_cell.z);
    const std::size_t highest = std::max(z, highest_cell.z);
    const numeric::LabelledRegions bodies =
        numeric::label(layers_of(valid, lowest, highest), numeric::face_structure_3d());
    std::set<std::int32_t> part_bodies;
    for (const GridIndex& cell : set_cells(part)) {
        part_bodies.insert(bodies.labels.at({.z = z - lowest, .y = cell.y, .x = cell.x}));
    }
    part_bodies.erase(0);
    return std::ranges::any_of(cells, [&](const GridIndex& cell) {
        return part_bodies.contains(bodies.labels.at({.z = cell.z - lowest, .y = cell.y, .x = cell.x}));
    });
}

/// The ring layer nearest to a feature (the lower of equally near ones), or none when every ring layer is more than
/// max_layers away.
std::optional<std::size_t> nearest_ring_layer(std::span<const std::size_t> layers, std::span<const GridIndex> cells,
                                              int max_layers) {
    std::size_t best_gap = std::numeric_limits<std::size_t>::max();
    std::size_t best_layer = 0;
    for (const std::size_t layer : layers) {
        std::size_t gap = std::numeric_limits<std::size_t>::max();
        for (const GridIndex& cell : cells) {
            gap = std::min(gap, cell.z > layer ? cell.z - layer : layer - cell.z);
        }
        if (gap < best_gap) {
            best_gap = gap;
            best_layer = layer;
        }
    }
    if (std::cmp_greater(best_gap, max_layers)) {
        return std::nullopt;
    }
    return best_layer;
}

/// Whether any cell of a one-layer mask is set in layer z of the rings.
bool overlaps_rings(const EditableGrid& rings, std::size_t z, const Grid3D<std::uint8_t>& part) {
    return std::ranges::any_of(set_cells(part), [&rings, z](const GridIndex& cell) {
        return rings.at({.z = z, .y = cell.y, .x = cell.x}) != 0;
    });
}

/// The ring layers of one trim colour and the areas of their ringed parts (Python's `reference_areas`).
struct RingLayers {
    std::vector<std::size_t> layers;                         ///< the ring layers, lowest first
    std::vector<std::vector<std::int64_t>> reference_areas;  ///< per ring layer, the areas of its ringed parts
};

/// Gives a ring-less feature the outline of the part it snaps to, when it may; returns whether it did.
bool snap_feature(EditableGrid& rings, const SnapScene& scene, std::span<const GridIndex> cells,
                  const RingLayers& ring_layers, const SnapOptions& options) {
    const std::optional<std::size_t> z = nearest_ring_layer(ring_layers.layers, cells, options.max_layers);
    if (!z.has_value()) {
        return false;
    }
    const Grid3D<std::uint8_t> part = part_under(scene.valid, *z, cells);
    if (!has_set_cell(part) || overlaps_rings(rings, *z, part)) {
        return false;
    }
    const auto layer_index =
        static_cast<std::size_t>(std::ranges::find(ring_layers.layers, *z) - ring_layers.layers.begin());
    if (!is_similar_size(static_cast<std::int64_t>(count_set(part)), ring_layers.reference_areas.at(layer_index),
                         options.min_area_ratio) ||
        !is_same_body(part, *z, scene.valid, cells)) {
        return false;
    }
    rings.set_all(moved_to_layer(set_cells(part_outline(part)), *z), 1);
    return true;
}

/// Widens the rings of layer z to the surface cells of their parts.
void widen_layer(EditableGrid& widened, const SnapScene& scene, const Grid3D<std::uint8_t>& rings, std::size_t z) {
    const numeric::LabelledRegions parts = layer_parts(scene.valid, z);
    const std::set<std::int32_t> ringed = ringed_parts(parts, layer_of(rings, z));
    std::vector<GridIndex> band;
    for (const GridIndex& cell : set_cells(layer_of(scene.surface, z))) {
        if (ringed.contains(parts.labels.at(cell))) {
            band.push_back(cell);
        }
    }
    widened.set_all(moved_to_layer(band, z), 1);
}

/// Python's `snap_rings`: the rings of one trim colour with the rings of the ring-less features that snap.
SnappedRings snap_rings(const SnapScene& scene, const TrimRing& trim, const SnapOptions& options) {
    RingLayers ring_layers{.layers = layers_with_rings(trim.rings), .reference_areas = {}};
    if (ring_layers.layers.empty()) {
        return {.rings = trim.rings, .added = 0};
    }
    for (const std::size_t z : ring_layers.layers) {
        ring_layers.reference_areas.push_back(ringed_part_areas(scene.valid, z, trim.rings));
    }
    const numeric::LabelledRegions features =
        numeric::label(mask_and_not(cells_of_colour(scene.lego, trim.colour_id, scene.valid), trim.rings),
                       numeric::cube_structure_3d());
    EditableGrid rings(trim.rings);
    std::size_t added = 0;
    for (const std::vector<GridIndex>& cells : cells_by_region(features)) {
        added += snap_feature(rings, scene, cells, ring_layers, options) ? 1U : 0U;
    }
    return {.rings = rings.grid(), .added = added};
}

/// Python's `visible_bands`: every ring widened to the surface cells of its part in its layer.
Grid3D<std::uint8_t> visible_bands(const SnapScene& scene, const Grid3D<std::uint8_t>& rings) {
    EditableGrid widened(rings);
    for (const std::size_t z : layers_with_rings(rings)) {
        widen_layer(widened, scene, rings, z);
    }
    return widened.grid();
}

void require_same_shape(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& other) {
    if (lego.shape() != other.shape()) {
        throw Error("trim snapping needs grids of one shape");
    }
}

}  // namespace

Grid3D<std::uint8_t> part_outline(const Grid3D<std::uint8_t>& part) {
    return mask_and_not(part, numeric::binary_erosion(part, numeric::cross_structure_2d(), 1));
}

SnappedTrim snap_all(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& valid,
                     const Grid3D<std::uint8_t>& surface, const TrimRings& trim, const SnapOptions& options) {
    require_same_shape(lego, valid);
    require_same_shape(lego, surface);
    const SnapScene scene{.lego = lego, .valid = mask_and(valid, valid), .surface = mask_and(surface, surface)};
    SnappedTrim snapped;
    for (const TrimRing& entry : trim) {
        require_same_shape(lego, entry.rings);
        const SnappedRings rings = snap_rings(scene, entry, options);
        Grid3D<std::uint8_t> widened = visible_bands(scene, rings.rings);
        Grid3D<std::uint8_t> strays = mask_and_not(cells_of_colour(lego, entry.colour_id, scene.valid), widened);
        snapped.trim.push_back({
            .colour_id = entry.colour_id,
            .rings = std::move(widened),
            .strays = std::move(strays),
        });
        snapped.added_rings += rings.added;
    }
    return snapped;
}

std::vector<int> trim_colour_ids(const TrimRings& trim) {
    std::vector<int> ids;
    ids.reserve(trim.size());
    for (const TrimRing& entry : trim) {
        ids.push_back(entry.colour_id);
    }
    return ids;
}

Grid3D<std::uint8_t> all_rings(const GridShape& shape, const TrimRings& trim) {
    Grid3D<std::uint8_t> rings = mask_of_cells(shape, {});
    for (const TrimRing& entry : trim) {
        rings = mask_or(rings, entry.rings);
    }
    return rings;
}

RecolouredCells clear_strays(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& surface,
                             const TrimRings& trim) {
    require_same_shape(lego, surface);
    const Grid3D<std::uint8_t> is_trim = cells_of_colours(lego, trim_colour_ids(trim));
    const Grid3D<std::uint8_t> strays = mask_and_not(mask_and(surface, is_trim), all_rings(lego.shape(), trim));
    return {
        .colours = fill_from_nearest(lego, mask_and_not(surface, is_trim), strays),
        .changed_cells = count_set(strays),
    };
}

}  // namespace itb::colours
