// Python's placement.py `_anchor_floating`, `_merge_plates`, `_swap_in_l_pieces`, `_figure_box_to_grid` and
// `PassContext`, and `l_pieces.stability_score`.

#include "itb/packing/repair_passes.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include "itb/analysis/contact_graph.hpp"
#include "itb/core/consts.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/packing/anchor_floating.hpp"
#include "itb/packing/l_pieces.hpp"
#include "itb/packing/merge_plates.hpp"
#include "itb/packing/retile_setting.hpp"
#include "itb/packing/standard_sizes.hpp"

namespace itb::packing {
namespace {

/// A joint with at most this many studs is weak (stability.py `WEAK_STUDS`).
constexpr int WEAK_STUDS = 1;

/// Python's `_count_big_weak_joints`: the bridges of at most WEAK_STUDS studs with at least hang_min pieces on each
/// side.
/// @param contacts the contact graph.
/// @param graph its parts and bridges.
/// @param hang_min the smallest side that counts.
/// @return the count.
std::int64_t count_big_weak_joints(const analysis::Contacts& contacts, const analysis::GraphAnalysis& graph,
                                   std::size_t hang_min) {
    std::map<std::size_t, std::size_t> pieces_of_part;
    for (const analysis::ComponentSize& part : graph.component_sizes) {
        pieces_of_part.emplace(part.component, part.pieces);
    }
    std::int64_t count = 0;
    for (const analysis::Bridge& bridge : graph.bridges) {
        if (contacts.at(bridge.piece).studs_with(bridge.child).value_or(0) > WEAK_STUDS) {
            continue;
        }
        const std::size_t total = pieces_of_part.at(graph.component.at(bridge.piece));
        if (std::min(bridge.child_side_pieces, total - bridge.child_side_pieces) >= hang_min) {
            ++count;
        }
    }
    return count;
}

/// Python's `_count_single_stud_footings`: pieces of the first figure layer that touch the base with one stud.
/// @param bricks the pieces.
/// @param contacts their contact graph.
/// @param base_layers the stand's plate layers.
/// @return the count, 0 without a base.
std::int64_t count_single_stud_footings(const std::vector<PlacedBrick>& bricks, const analysis::Contacts& contacts,
                                        int base_layers) {
    if (base_layers == 0) {
        return 0;
    }
    std::int64_t count = 0;
    for (std::size_t index = 0; index < bricks.size(); ++index) {
        if (bricks.at(index).z != base_layers) {
            continue;
        }
        int base_studs = 0;
        for (const analysis::Contact& contact : contacts.at(index).contacts()) {
            base_studs += bricks.at(contact.piece).z < base_layers ? contact.studs : 0;
        }
        count += base_studs == 1 ? 1 : 0;
    }
    return count;
}

}  // namespace

StabilityScore stability_score(const std::vector<PlacedBrick>& bricks, const GridShape& shape, int base_layers,
                               std::size_t hang_min) {
    if (bricks.empty()) {
        throw Error("the stability score needs at least one piece");
    }
    const analysis::Contacts contacts = analysis::build_contacts(bricks, shape);
    const analysis::GraphAnalysis graph = analysis::analyse_graph(contacts);
    const std::size_t main_pieces =
        std::ranges::max(graph.component_sizes, {}, &analysis::ComponentSize::pieces).pieces;
    return {
        static_cast<std::int64_t>(bricks.size() - main_pieces),
        count_big_weak_joints(contacts, graph, hang_min),
        count_single_stud_footings(bricks, contacts, base_layers),
    };
}

std::vector<Footprint> pass_sizes(const PassContext& context) {
    return context.stock == nullptr ? standard_sizes() : sizes_with(*context.stock, standard_sizes());
}

AnchorPass anchor_floating(const std::vector<PlacedBrick>& bricks, const PassContext& context, int mode) {
    const int tallest_neighbour = mode >= ANCHOR_SPLITS_BRICKS_MODE ? BRICK_HEIGHT_PLATES : PLATE_HEIGHT_PLATES;
    const RetileSetting setting{
        .grid_shape = context.grid.shape(),
        .sizes = pass_sizes(context),
        .score =
            [&context](const std::vector<PlacedBrick>& trial) {
                return stability_score(trial, context.grid.shape(), context.base_layers, context.hang_min);
            },
        .stock = context.stock,
    };
    return anchor_floating_pieces(bricks, setting, tallest_neighbour);
}

MergePass merge_neighbour_plates(const std::vector<PlacedBrick>& bricks, const PassContext& context) {
    std::vector<Footprint> sizes = pass_sizes(context);
    for (const Footprint& extra : anchor_extra_sizes()) {
        if (std::ranges::find(sizes, extra) == sizes.end()) {
            sizes.push_back(extra);
        }
    }
    std::ranges::sort(sizes, {}, [](const Footprint& size) { return std::pair{size.width_studs, size.depth_studs}; });
    const RetileSetting setting{
        .grid_shape = context.grid.shape(),
        .sizes = std::move(sizes),
        .score =
            [&context](const std::vector<PlacedBrick>& trial) {
                return stability_score(trial, context.grid.shape(), context.base_layers, context.hang_min);
            },
        .stock = context.stock,
    };
    return merge_plates(bricks, setting, context.visible, context.base_layers);
}

LSkipBox figure_box_to_grid(const Box& box, int base_layers, int margin) {
    return {
        .z0 = box.z.start + base_layers,
        .z1 = box.z.stop + base_layers,
        .y0 = box.y.start + margin,
        .y1 = box.y.stop + margin,
        .x0 = box.x.start + margin,
        .x1 = box.x.stop + margin,
    };
}

LPass swap_in_l_pieces(const std::vector<PlacedBrick>& bricks, const PassContext& context, int margin,
                       const std::vector<Box>& skip_boxes) {
    if (context.stock == nullptr) {
        return {.bricks = bricks, .placed = {}};
    }
    LOptions options{.base_layers = context.base_layers, .hang_min = context.hang_min, .skip = {}};
    for (const Box& box : skip_boxes) {
        options.skip.push_back(figure_box_to_grid(box, context.base_layers, margin));
    }
    return use_l_pieces(bricks, context.grid.shape(), context.visible, context.stock, options);
}

}  // namespace itb::packing
