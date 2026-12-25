#include "itb/colours/trim_rings.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "cell_masks.hpp"
#include "itb/colours/fill_from_nearest.hpp"
#include "itb/colours/trim_snap.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "itb/numeric/label.hpp"
#include "itb/numeric/structure.hpp"

namespace itb::colours {
namespace {

/// The ring of one trim feature: its layer and the part outline there (a grid of one layer).
struct ClusterRing {
    std::size_t z{0};           ///< the ring layer
    Grid3D<std::uint8_t> ring;  ///< 1 for a ring cell of that layer
};

/// The layers of a feature by number of its cells, most first, the lower of equal layers first (Python's
/// `argsort(-cells_per_layer, kind="stable")` without empty layers).
std::vector<std::size_t> layers_by_cell_count(std::span<const GridIndex> cells, std::size_t layer_count) {
    std::vector<std::size_t> cells_per_layer(layer_count, 0);
    for (const GridIndex& cell : cells) {
        ++cells_per_layer.at(cell.z);
    }
    std::vector<std::size_t> layers;
    for (std::size_t z = 0; z < layer_count; ++z) {
        if (cells_per_layer.at(z) > 0) {
            layers.push_back(z);
        }
    }
    std::ranges::stable_sort(layers, [&cells_per_layer](std::size_t first, std::size_t second) {
        return cells_per_layer.at(first) > cells_per_layer.at(second);
    });
    return layers;
}

/// The part of layer z under most of the feature's cells there, the lowest number of equally many (numpy's
/// `ids[np.argmax(counts)]` of `unique(part_labels[cells[z]])`), as a grid of one layer.
Grid3D<std::uint8_t> busiest_part(const numeric::LabelledRegions& parts, std::span<const GridIndex> layer_cells) {
    std::map<std::int32_t, std::size_t> count_by_part;
    for (const GridIndex& cell : layer_cells) {
        ++count_by_part.try_emplace(parts.labels.at({.z = 0, .y = cell.y, .x = cell.x}), 0).first->second;
    }
    auto busiest = count_by_part.begin();
    for (auto entry = count_by_part.begin(); entry != count_by_part.end(); ++entry) {
        if (entry->second > busiest->second) {
            busiest = entry;
        }
    }
    std::vector<std::uint8_t> part;
    part.reserve(parts.labels.values().size());
    for (const std::int32_t label : parts.labels.values()) {
        part.push_back(label == busiest->first ? 1 : 0);
    }
    return {parts.labels.shape(), std::move(part)};
}

/// Python's `_cluster_ring`: the first layer of the feature (by number of its cells) whose part outline it covers well.
std::optional<ClusterRing> cluster_ring(std::span<const GridIndex> cells, const Grid3D<std::uint8_t>& valid,
                                        const TrimRingLimits& limits) {
    for (const std::size_t z : layers_by_cell_count(cells, valid.shape().layers)) {
        std::vector<GridIndex> layer_cells;
        std::ranges::copy_if(cells, std::back_inserter(layer_cells),
                             [z](const GridIndex& cell) { return cell.z == z; });
        const numeric::LabelledRegions parts = numeric::label(layer_of(valid, z), numeric::cross_structure_2d());
        Grid3D<std::uint8_t> ring = part_outline(busiest_part(parts, layer_cells));
        const auto covered = static_cast<std::size_t>(std::ranges::count_if(
            layer_cells, [&ring](const GridIndex& cell) { return is_set(ring, {.z = 0, .y = cell.y, .x = cell.x}); }));
        if (std::cmp_greater_equal(covered, limits.min_cells) &&
            static_cast<double>(covered) >= limits.min_fraction * static_cast<double>(count_set(ring))) {
            return ClusterRing{.z = z, .ring = std::move(ring)};
        }
    }
    return std::nullopt;
}

/// The rings and strays of one trim colour.
TrimRing rings_of_colour(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& valid, int trim_id,
                         const TrimRingLimits& limits) {
    EditableGrid rings(mask_of_cells(lego.shape(), {}));
    EditableGrid strays(mask_of_cells(lego.shape(), {}));
    const numeric::LabelledRegions clusters =
        numeric::label(cells_of_colour(lego, trim_id, valid), numeric::cube_structure_3d());
    for (const std::vector<GridIndex>& cells : cells_by_region(clusters)) {
        if (std::cmp_less(cells.size(), limits.min_cells)) {
            continue;
        }
        const std::optional<ClusterRing> found = cluster_ring(cells, valid, limits);
        if (found.has_value()) {
            rings.set_all(moved_to_layer(set_cells(found->ring), found->z), 1);
            strays.set_all(cells, 1);
        }
    }
    return {.colour_id = trim_id, .rings = rings.grid(), .strays = mask_and_not(strays.grid(), rings.grid())};
}

}  // namespace

TrimRings trim_ring_mask(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& grid,
                         std::span<const int> trim_ids, const TrimRingLimits& limits) {
    if (lego.shape() != grid.shape()) {
        throw Error("trim_ring_mask needs colours and grid of one shape");
    }
    const Grid3D<std::uint8_t> valid = mask_and(grid, grid);
    TrimRings trim;
    for (const int trim_id : trim_ids) {
        if (std::ranges::find(trim, trim_id, &TrimRing::colour_id) == trim.end()) {
            trim.push_back(rings_of_colour(lego, valid, trim_id, limits));
        }
    }
    return trim;
}

SnappedTrimRings snap_trim_to_rings(const Grid3D<std::uint8_t>& lego, const Grid3D<std::uint8_t>& grid,
                                    const Grid3D<std::uint8_t>& surface, const TrimRings& trim,
                                    const ColourOptions& colour) {
    const SnapOptions options{
        .max_layers = colour.trim_snap_layers,
        .min_area_ratio = colour.trim_snap_min_area_ratio,
    };
    SnappedTrim snapped = snap_all(lego, grid, surface, trim, options);
    Grid3D<std::uint8_t> strays = mask_of_cells(lego.shape(), {});
    for (TrimRing& entry : snapped.trim) {
        strays = mask_or(strays, entry.strays);
        entry.strays = mask_of_cells(lego.shape(), {});
    }
    const Grid3D<std::uint8_t> sources = mask_and_not(surface, cells_of_colours(lego, trim_colour_ids(snapped.trim)));
    return {
        .colours = fill_from_nearest(lego, sources, strays),
        .trim = std::move(snapped.trim),
        .added_rings = snapped.added_rings,
        .stray_cells = count_set(strays),
    };
}

}  // namespace itb::colours
