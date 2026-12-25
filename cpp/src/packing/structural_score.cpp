#include "itb/packing/structural_score.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <iterator>
#include <numeric>
#include <utility>
#include <vector>

#include "itb/analysis/contact_graph.hpp"
#include "itb/core/error.hpp"
#include "itb/core/model.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/packing/assembly.hpp"
#include "itb/packing/standard_sizes.hpp"

namespace itb::packing {
namespace {

/// The studs of a weak joint: a joint with at most this many studs is weak (Python's `<= 1`).
constexpr int WEAK_JOINT_STUDS = 1;
/// The studs of a single-stud footing.
constexpr int FOOTING_STUDS = 1;
/// The height of a plate, in plates.
constexpr int PLATE_HEIGHT_PLATES = 1;

/// The pieces of the main part.
/// @param analysis an analysis.
/// @return the count.
std::size_t main_pieces(const AssemblyAnalysis& analysis) {
    const auto main =
        std::ranges::find(analysis.live_components, analysis.main_component, &analysis::ComponentSize::component);
    return main->pieces;
}

/// The studs that hold a bridge.
/// @param assembly the assembly.
/// @param bridge the bridge.
/// @return the studs its two pieces share.
int studs_of(const Assembly& assembly, const analysis::Bridge& bridge) {
    return assembly.contacts().at(bridge.piece).studs_with(bridge.child).value_or(0);
}

/// Python's `_weak_joint_sizes`: the pieces on the smaller side of every single-stud joint of the main part that hangs
/// at least hang_min pieces.
/// @param assembly the assembly.
/// @param analysis its analysis.
/// @param hang_min the smallest side that counts.
/// @return the sizes, in bridge order.
std::vector<std::size_t> weak_joint_sizes(const Assembly& assembly, const AssemblyAnalysis& analysis,
                                          std::size_t hang_min) {
    const std::size_t total = main_pieces(analysis);
    std::vector<std::size_t> sizes;
    for (const analysis::Bridge& bridge : analysis.bridges) {
        const std::size_t smaller = std::min(bridge.child_side_pieces, total - bridge.child_side_pieces);
        if (analysis.component.at(bridge.piece) == analysis.main_component &&
            studs_of(assembly, bridge) <= WEAK_JOINT_STUDS && smaller >= hang_min) {
            sizes.push_back(smaller);
        }
    }
    return sizes;
}

/// Python's `_footing_count`.
/// @param assembly the assembly.
/// @return the single-stud footings (0 without a base).
std::size_t footing_count(const Assembly& assembly) {
    std::size_t count = 0;
    for (std::size_t index = 0; index < assembly.bricks().size(); ++index) {
        count += is_footing(assembly, index) ? 1U : 0U;
    }
    return count;
}

/// The sizes of the parts other than the main one, in part order.
/// @param analysis an analysis.
/// @return the sizes.
std::vector<std::size_t> loose_sizes(const AssemblyAnalysis& analysis) {
    std::vector<std::size_t> sizes;
    for (const analysis::ComponentSize& size : analysis.live_components) {
        if (size.component != analysis.main_component) {
            sizes.push_back(size.pieces);
        }
    }
    return sizes;
}

/// The sum of sizes.
/// @param sizes the sizes.
/// @return their sum.
std::size_t sum_of(const std::vector<std::size_t>& sizes) {
    return std::accumulate(sizes.begin(), sizes.end(), std::size_t{0});
}

/// The weak-joint issues of the main part, in bridge order.
/// @param assembly the assembly.
/// @param analysis its analysis.
/// @param hang_min the smallest hanging side that counts.
/// @return the issues.
std::vector<Issue> weak_joint_issues(const Assembly& assembly, const AssemblyAnalysis& analysis, std::size_t hang_min) {
    const std::size_t total = main_pieces(analysis);
    std::vector<Issue> issues;
    for (const analysis::Bridge& bridge : analysis.bridges) {
        if (analysis.component.at(bridge.piece) != analysis.main_component ||
            studs_of(assembly, bridge) > WEAK_JOINT_STUDS) {
            continue;
        }
        const bool child_hangs = bridge.child_side_pieces <= total - bridge.child_side_pieces;
        const std::size_t root = child_hangs ? bridge.child : bridge.piece;
        const std::size_t partner = child_hangs ? bridge.piece : bridge.child;
        const std::size_t hanging = child_hangs ? bridge.child_side_pieces : total - bridge.child_side_pieces;
        if (hanging >= hang_min) {
            issues.push_back({.size = hanging, .kind = IssueKind::WEAK, .root = root, .extra = {root, partner}});
        }
    }
    return issues;
}

}  // namespace

std::vector<Footprint> piece_sizes(const Assembly& assembly) {
    return assembly.stock() == nullptr ? standard_sizes() : sizes_with(*assembly.stock(), standard_sizes());
}

bool is_footing(const Assembly& assembly, std::size_t index) {
    const int base_layers = assembly.base_layers();
    if (base_layers <= 0 || index >= assembly.bricks().size() || !assembly.bricks().at(index).has_value() ||
        assembly.piece(index).z != base_layers) {
        return false;
    }
    int studs_on_base = 0;
    for (const analysis::Contact& contact : assembly.contacts().at(index).contacts()) {
        studs_on_base += assembly.piece(contact.piece).z < base_layers ? contact.studs : 0;
    }
    return studs_on_base == FOOTING_STUDS;
}

StructuralScore score(const Assembly& assembly, std::size_t hang_min) {
    const AssemblyAnalysis analysis = assembly.analyse();
    const std::vector<std::size_t> loose = loose_sizes(analysis);
    const std::vector<std::size_t> weak = weak_joint_sizes(assembly, analysis, hang_min);
    return {
        .loose_pieces = sum_of(loose),
        .loose_groups = loose.size(),
        .weak_joints = weak.size(),
        .weak_joint_pieces = sum_of(weak),
        .footings = footing_count(assembly),
    };
}

DropScore score_drop(const Assembly& assembly, const DropLimits& limits) {
    const AssemblyAnalysis analysis = assembly.analyse();
    const std::vector<std::size_t> groups = loose_sizes(analysis);
    std::vector<std::size_t> loose;
    std::ranges::copy_if(groups, std::back_inserter(loose),
                         [&limits](std::size_t size) { return size > limits.drop_max; });
    const std::vector<std::size_t> weak = weak_joint_sizes(assembly, analysis, limits.hang_min);
    return {
        .loose_pieces = sum_of(loose),
        .loose_groups = loose.size(),
        .weak_joints = weak.size(),
        .weak_joint_pieces = sum_of(weak),
        .footings = footing_count(assembly),
        .orphan_pieces = sum_of(groups) - sum_of(loose),
    };
}

IssueReport find_issues(const Assembly& assembly, std::size_t hang_min) {
    AssemblyAnalysis analysis = assembly.analyse();
    std::vector<Issue> issues;
    for (LooseGroup& group : assembly.loose_groups(analysis)) {
        const std::size_t root = group.pieces.front();
        issues.push_back(
            {.size = group.pieces.size(), .kind = IssueKind::LOOSE, .root = root, .extra = std::move(group.pieces)});
    }
    std::ranges::move(weak_joint_issues(assembly, analysis, hang_min), std::back_inserter(issues));
    for (std::size_t index = 0; index < assembly.bricks().size(); ++index) {
        if (is_footing(assembly, index)) {
            issues.push_back({.size = 1, .kind = IssueKind::FOOTING, .root = index, .extra = {index}});
        }
    }
    return {
        .component = std::move(analysis.component),
        .main_component = analysis.main_component,
        .issues = std::move(issues),
    };
}

std::size_t to_plates(Assembly& assembly, const PieceLayer& target) {
    const std::size_t index = target.piece;
    const int z = target.z;
    const PlacedBrick brick = assembly.piece(index);
    if (brick.h_plates == PLATE_HEIGHT_PLATES) {
        return index;
    }
    if (z < brick.z || z >= brick.z + brick.h_plates) {
        throw Error(std::format("layer {} is not a layer of the piece at layers {} to {}", z, brick.z,
                                brick.z + brick.h_plates - 1));
    }
    assembly.remove(index);
    std::size_t plate_at_z = index;
    for (int layer = brick.z; layer < brick.z + brick.h_plates; ++layer) {
        const PlacedBrick plate{
            .x = brick.x,
            .y = brick.y,
            .z = layer,
            .w = brick.w,
            .d = brick.d,
            .h_plates = PLATE_HEIGHT_PLATES,
            .colour = brick.colour,
        };
        const std::size_t added = assembly.add(plate);
        plate_at_z = layer == z ? added : plate_at_z;
    }
    return plate_at_z;
}

}  // namespace itb::packing
