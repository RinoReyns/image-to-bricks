#include "tie_candidates.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <optional>
#include <tuple>
#include <utility>
#include <vector>

#include "itb/analysis/contact_graph.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/numeric/python_set.hpp"
#include "itb/packing/assembly.hpp"
#include "itb/packing/joint_retile.hpp"
#include "itb/packing/layer_packer.hpp"
#include "itb/packing/structural_score.hpp"

namespace itb::packing {
namespace {

/// The height of a plate, in plates.
constexpr int PLATE_HEIGHT_PLATES = 1;
/// A brick split into plates needs this many plates (`PLATES_PER_BRICK`).
constexpr std::int64_t PLATES_PER_BRICK = 3;
/// Best tie pieces kept per neighbour pair (`TIE_OPTIONS_PER_PAIR`).
constexpr std::size_t TIE_OPTIONS_PER_PAIR = 6;
/// A lateral neighbour pair at a layer: a hanging piece and a piece of the rest (Python's key (a, b, z) of `_pairs`).
struct NeighbourPair {
    std::size_t hanging;  ///< The hanging piece.
    std::size_t rest;     ///< Its neighbour on the other side.
    int z;                ///< The layer.
    int shared_edge;      ///< Studs of edge the two share at that layer.
};

/// The neighbour pairs found so far and where each sits in the list (Python's dict of `_pairs`).
struct PairList {
    std::vector<NeighbourPair> pairs;                                        ///< The pairs, first seen first.
    std::map<std::tuple<std::size_t, std::size_t, int>, std::size_t> place;  ///< (a, b, z) -> place in pairs.
};

/// The studs next to a piece's four sides (Python's `sides` of `_pairs`): left, right, front, back.
/// @param piece the piece.
/// @return the studs, maybe outside the grid.
std::vector<Stud> side_studs(const PlacedBrick& piece) {
    std::vector<Stud> sides;
    for (int y = piece.y; y < piece.y + piece.d; ++y) {
        sides.push_back({.x = piece.x - 1, .y = y});
    }
    for (int y = piece.y; y < piece.y + piece.d; ++y) {
        sides.push_back({.x = piece.x + piece.w, .y = y});
    }
    for (int x = piece.x; x < piece.x + piece.w; ++x) {
        sides.push_back({.x = x, .y = piece.y - 1});
    }
    for (int x = piece.x; x < piece.x + piece.w; ++x) {
        sides.push_back({.x = x, .y = piece.y + piece.d});
    }
    return sides;
}

/// The piece of the rest at a stud of a layer, if any.
/// @param problem the issue.
/// @param z the layer.
/// @param stud the stud, maybe outside the grid.
/// @return the piece, or nothing.
std::optional<std::size_t> rest_piece_at(const TieProblem& problem, int z, const Stud& stud) {
    const Assembly& assembly = *problem.assembly;
    if (!is_inside(assembly, stud.y, stud.x)) {
        return std::nullopt;
    }
    const std::int32_t owner = assembly.owner_at(grid_cell(z, stud.y, stud.x));
    if (owner == NO_OWNER) {
        return std::nullopt;
    }
    const auto piece = static_cast<std::size_t>(owner);
    if (is_hanging(problem, piece) || !in_rest(problem, piece)) {
        return std::nullopt;
    }
    return piece;
}

/// Counts one stud of edge between a hanging piece and a piece of the rest at a layer.
/// @param list the pairs so far.
/// @param hanging the hanging piece.
/// @param rest the piece of the rest, if any.
/// @param z the layer.
void count_edge(PairList& list, std::size_t hanging, const std::optional<std::size_t>& rest, int z) {
    if (!rest.has_value()) {
        return;
    }
    const auto [entry, is_new] = list.place.try_emplace({hanging, *rest, z}, list.pairs.size());
    if (is_new) {
        list.pairs.push_back({.hanging = hanging, .rest = *rest, .z = z, .shared_edge = 0});
    }
    ++list.pairs.at(entry->second).shared_edge;
}

/// Counts the edges of one hanging piece with the rest, layer by layer.
/// @param problem the issue.
/// @param hanging the hanging piece.
/// @param list the pairs so far.
void count_piece_edges(const TieProblem& problem, std::size_t hanging, PairList& list) {
    const PlacedBrick& piece = problem.assembly->piece(hanging);
    const std::vector<Stud> sides = side_studs(piece);
    for (int z = piece.z; z < piece.z + piece.h_plates; ++z) {
        for (const Stud& stud : sides) {
            count_edge(list, hanging, rest_piece_at(problem, z, stud), z);
        }
    }
}

/// Python's `_pairs`: lateral neighbours (a hanging, b in the rest) at each layer with their shared edge, in the
/// order Python's dict lists them.
/// @param problem the issue.
/// @return the pairs.
std::vector<NeighbourPair> neighbour_pairs(const TieProblem& problem) {
    PairList list;
    for (const std::int64_t hanging : problem.hanging.in_order()) {
        count_piece_edges(problem, static_cast<std::size_t>(hanging), list);
    }
    return std::move(list.pairs);
}

/// The studs one piece shares with each piece of a layer, ascending by piece (`np.unique` with counts).
/// @param assembly the assembly.
/// @param rect the footprint.
/// @param z the layer, inside the grid.
/// @return the studs by piece.
std::map<std::size_t, std::int64_t> studs_by_piece(const Assembly& assembly, const Rect& rect, int z) {
    std::map<std::size_t, std::int64_t> studs;
    for (const Stud& stud : footprint_studs(rect)) {
        const std::int32_t owner = assembly.owner_at(grid_cell(z, stud.y, stud.x));
        if (owner != NO_OWNER) {
            ++studs[static_cast<std::size_t>(owner)];
        }
    }
    return studs;
}

/// Whether a piece taller than a plate has a layer at z (a split brick's sibling plates count for its own side).
/// @param piece the piece.
/// @param z the layer.
/// @return true for a brick with a layer at z.
bool counts_as_sibling(const PlacedBrick& piece, int z) {
    return piece.h_plates > 1 && piece.z <= z && z < piece.z + piece.h_plates;
}

/// The studs a spanning piece shares with one piece of the layer above or below.
struct SharedStuds {
    std::size_t piece{0};   ///< The piece.
    std::int64_t studs{0};  ///< The studs shared.
    int z{0};               ///< Its layer.
};

/// The side a piece's shared studs count for (Python's branches of `_gain`).
/// @param problem the issue.
/// @param pair the tie's pair.
/// @param shared the piece, its studs and layer.
/// @return (studs for the hanging side, studs for the other side).
std::pair<std::int64_t, std::int64_t> side_share(const TieProblem& problem, const NeighbourPair& pair,
                                                 const SharedStuds& shared) {
    const Assembly& assembly = *problem.assembly;
    if (shared.piece == pair.hanging) {
        return {counts_as_sibling(assembly.piece(pair.hanging), shared.z) ? shared.studs : 0, 0};
    }
    if (shared.piece == pair.rest) {
        return {0, counts_as_sibling(assembly.piece(pair.rest), shared.z) ? shared.studs : 0};
    }
    if (is_hanging(problem, shared.piece)) {
        return {shared.studs, 0};
    }
    return {0, in_rest(problem, shared.piece) ? shared.studs : 0};
}

/// Python's `_gain`: the studs a piece at rect shares above and below with the hanging side and the other side.
/// @param problem the issue.
/// @param rect the piece's footprint.
/// @param pair the tie's pair (its pieces as they are, not as plates).
/// @param height the piece's height in plates.
/// @return (studs with the hanging side, studs with the other side).
std::pair<std::int64_t, std::int64_t> tie_gain(const TieProblem& problem, const Rect& rect, const NeighbourPair& pair,
                                               int height) {
    std::int64_t hanging_studs = 0;
    std::int64_t rest_studs = 0;
    for (const int z : {pair.z + height, pair.z - 1}) {
        if (!is_inside_layer(*problem.assembly, z)) {
            continue;
        }
        for (const auto& [piece, studs] : studs_by_piece(*problem.assembly, rect, z)) {
            const auto [hanging_part, rest_part] = side_share(problem, pair, {.piece = piece, .studs = studs, .z = z});
            hanging_studs += hanging_part;
            rest_studs += rest_part;
        }
    }
    return {hanging_studs, rest_studs};
}

/// Python's `_split_need`: 1 when a brick that gets split into 3 plates needs plates that are not owned.
/// @param assembly the assembly.
/// @param piece the piece.
/// @return 0 without a stock, for a plate, or when 3 plates of its size and colour are free.
std::int64_t split_need(const Assembly& assembly, const PlacedBrick& piece) {
    if (assembly.stock() == nullptr || piece.h_plates == PLATE_HEIGHT_PLATES) {
        return 0;
    }
    const std::int64_t free =
        free_pieces(*assembly.stock(), make_key(PLATE_HEIGHT_PLATES, piece.w, piece.d, piece.colour));
    return free >= PLATES_PER_BRICK ? 0 : 1;
}

/// Python's `_as_plate`: the piece itself if it is a plate, else its plate at layer z.
/// @param piece the piece.
/// @param z one of its layers.
/// @return the plate.
PlacedBrick as_plate(const PlacedBrick& piece, int z) {
    if (piece.h_plates == PLATE_HEIGHT_PLATES) {
        return piece;
    }
    PlacedBrick plate = piece;
    plate.z = z;
    plate.h_plates = PLATE_HEIGHT_PLATES;
    return plate;
}

/// A piece as a stock entry.
/// @param piece the piece.
/// @return its height, size and colour.
FreedPiece freed_of(const PlacedBrick& piece) {
    return {.height_plates = piece.h_plates, .width = piece.w, .depth = piece.d, .colour_id = piece.colour};
}

/// The pieces a tie gives back to the stock: both, when they have the same height (none when one is split).
/// @param first the hanging piece.
/// @param second its neighbour.
/// @return the freed pieces.
std::vector<FreedPiece> freed_by_tie(const PlacedBrick& first, const PlacedBrick& second) {
    if (first.h_plates != second.h_plates) {
        return {};
    }
    return {freed_of(first), freed_of(second)};
}

/// A spanning piece's rectangle.
/// @param option the option.
/// @return its rectangle.
Rect option_rect(const TieOption& option) {
    return {
        .x = static_cast<int>(option.at(OPTION_X)),
        .y = static_cast<int>(option.at(OPTION_Y)),
        .width = static_cast<int>(option.at(OPTION_WIDTH)),
        .depth = static_cast<int>(option.at(OPTION_DEPTH)),
    };
}

/// The pieces of a tie as plates at its layer when their heights differ (Python's `pa`, `pb`).
/// @param problem the issue.
/// @param pair the pair.
/// @return the two pieces or plates.
std::array<PlacedBrick, 2> tie_plates(const TieProblem& problem, const NeighbourPair& pair) {
    const PlacedBrick& first = problem.assembly->piece(pair.hanging);
    const PlacedBrick& second = problem.assembly->piece(pair.rest);
    if (first.h_plates == second.h_plates) {
        return {first, second};
    }
    return {as_plate(first, pair.z), as_plate(second, pair.z)};
}

/// The pieces to buy for a tie: the spanning piece unless owned once the pair goes back, and the split bricks' plates.
/// @param problem the issue.
/// @param pair the pair.
/// @param option the spanning piece (as tall as the pair's plates).
/// @return the need.
std::int64_t tie_need(const TieProblem& problem, const NeighbourPair& pair, const TieOption& option) {
    const Assembly& assembly = *problem.assembly;
    const PlacedBrick& first = assembly.piece(pair.hanging);
    const PlacedBrick& second = assembly.piece(pair.rest);
    const Rect rect = option_rect(option);
    const FreedPiece wanted{
        .height_plates = tie_plates(problem, pair).at(0).h_plates,
        .width = rect.width,
        .depth = rect.depth,
        .colour_id = static_cast<int>(option.at(OPTION_COLOUR)),
    };
    return need_after(assembly, wanted, freed_by_tie(first, second)) + split_need(assembly, first) +
           split_need(assembly, second);
}

/// The tie candidate of one option, if it touches both sides.
/// @param problem the issue.
/// @param pair the pair.
/// @param option the spanning piece.
/// @param region the pair's region.
/// @return the candidate, or nothing.
std::optional<TieCandidate> option_candidate(const TieProblem& problem, const NeighbourPair& pair,
                                             const TieOption& option, const TieRegion& region) {
    const std::array<PlacedBrick, 2> plates = tie_plates(problem, pair);
    const Rect rect = option_rect(option);
    const auto colour = static_cast<int>(option.at(OPTION_COLOUR));
    const auto [hanging_studs, rest_studs] = tie_gain(problem, rect, pair, plates.at(0).h_plates);
    if (rest_studs == 0 || (hanging_studs == 0 && problem.hanging.size() > 1)) {
        return std::nullopt;
    }
    const std::int64_t is_side_other = problem.component.at(pair.rest) == problem.main_component ? 0 : 1;
    return TieCandidate{
        .rank =
            {
                is_side_other,
                option.at(OPTION_RECOLOURED),
                tie_need(problem, pair, option),
                TIE_RANK,
                0,
                -std::min(hanging_studs, rest_studs),
                -pair.shared_edge,
            },
        .kind = RepairKind::TIE,
        .first = pair.hanging,
        .second = pair.rest,
        .z = pair.z,
        .rect = rect,
        .colour = colour,
        .region = region,
    };
}

/// The tie candidates of one neighbour pair.
/// @param problem the issue.
/// @param pair the pair.
/// @param visible [z, y, x] visible cells, or nullptr.
/// @param max_recolour the visible cells a tie may recolour.
/// @return up to TIE_OPTIONS_PER_PAIR candidates.
std::vector<TieCandidate> pair_candidates(const TieProblem& problem, const NeighbourPair& pair,
                                          const Grid3D<std::uint8_t>* visible, int max_recolour) {
    const std::array<PlacedBrick, 2> plates = tie_plates(problem, pair);
    const TieRegion region = tie_region(plates.at(0), plates.at(1), visible);
    const TieColouring colouring{.first_colour = plates.at(0).colour, .max_recolour = max_recolour};
    std::vector<TieCandidate> candidates;
    for (const TieOption& option : tie_options(*problem.assembly, region, colouring)) {
        std::optional<TieCandidate> candidate = option_candidate(problem, pair, option, region);
        if (candidate.has_value()) {
            candidates.push_back(std::move(*candidate));
        }
        if (candidates.size() == TIE_OPTIONS_PER_PAIR) {
            break;
        }
    }
    return candidates;
}

/// Packs a tie's remainder in the plates' layer and adds the pieces (Python's `pack_layer_staggered` of `_replace`).
/// @param assembly the assembly.
/// @param cells the remainder.
/// @param region the union box.
/// @param plate the hanging plate (its layer, height and colour).
void add_remainder(Assembly& assembly, const ColouredCells& cells, const TieRegion& region, const PlacedBrick& plate) {
    std::vector<PackedRect> packed;
    if (assembly.stock() != nullptr) {
        StockUse stock_use{.stock = *assembly.stock(), .height_plates = plate.h_plates, .fallback = plate.colour};
        packed = pack_layer_staggered(cells, std::nullopt, {}, stock_use);
    } else {
        packed = pack_layer_staggered(cells, std::nullopt, {});
    }
    for (const PackedRect& piece : packed) {
        assembly.add({
            .x = region.x0 + piece.rect.x,
            .y = region.y0 + piece.rect.y,
            .z = plate.z,
            .w = piece.rect.width,
            .d = piece.rect.depth,
            .h_plates = plate.h_plates,
            .colour = piece.colour_id.value_or(plate.colour),
        });
    }
}

/// Python's `_replace`: pieces a and b (plates at one layer) become the spanning piece and a re-tiling of the rest
/// of their region.
/// @param assembly the assembly.
/// @param pieces the two plates (a, b).
/// @param option the spanning piece.
/// @param region the union box.
void replace_pair(Assembly& assembly, const std::array<std::size_t, 2>& pieces, const ColouredRect& option,
                  const TieRegion& region) {
    const PlacedBrick first = assembly.piece(pieces.at(0));
    const ColouredCells cells = remainder_cells(region, option);
    assembly.remove(pieces.at(0));
    assembly.remove(pieces.at(1));
    assembly.add({
        .x = option.rect.x,
        .y = option.rect.y,
        .z = first.z,
        .w = option.rect.width,
        .d = option.rect.depth,
        .h_plates = first.h_plates,
        .colour = option.colour_id,
    });
    if (std::ranges::any_of(cells.cells.values(), [](std::uint8_t value) { return value != 0; })) {
        add_remainder(assembly, cells, region, first);
    }
}

/// The pieces left to visit by hanging_side and those already reached.
struct HangingWalk {
    std::size_t root{0};                    ///< The joint's hanging piece.
    std::size_t partner{0};                 ///< The piece it hangs on.
    numeric::PythonSet<std::int64_t> seen;  ///< The pieces reached, in order.
    std::vector<std::size_t> stack;         ///< The pieces to visit.
};

/// Visits one piece: its contacts not reached yet are reached and stacked, except across the cut joint.
/// @param assembly the assembly.
/// @param walk the walk.
/// @param piece the piece.
void visit_contacts(const Assembly& assembly, HangingWalk& walk, std::size_t piece) {
    for (const analysis::Contact& contact : assembly.contacts().at(piece).contacts()) {
        const bool is_cut_joint = piece == walk.root && contact.piece == walk.partner;
        if (!is_cut_joint && walk.seen.add(static_cast<std::int64_t>(contact.piece))) {
            walk.stack.push_back(contact.piece);
        }
    }
}

}  // namespace

GridIndex grid_cell(int z, int y, int x) {
    return {.z = static_cast<std::size_t>(z), .y = static_cast<std::size_t>(y), .x = static_cast<std::size_t>(x)};
}

bool is_inside(const Assembly& assembly, int y, int x) {
    return y >= 0 && x >= 0 && std::cmp_less(y, assembly.shape().rows) && std::cmp_less(x, assembly.shape().columns);
}

bool is_inside_layer(const Assembly& assembly, int z) {
    return z >= 0 && std::cmp_less(z, assembly.shape().layers);
}

std::vector<Stud> footprint_studs(const Rect& rect) {
    std::vector<Stud> studs;
    for (int y = rect.y; y < rect.y + rect.depth; ++y) {
        for (int x = rect.x; x < rect.x + rect.width; ++x) {
            studs.push_back({.x = x, .y = y});
        }
    }
    return studs;
}

std::int64_t need_after(const Assembly& assembly, const FreedPiece& wanted, const std::vector<FreedPiece>& freed) {
    if (assembly.stock() == nullptr) {
        return 0;
    }
    Stock fork = *assembly.stock();
    for (const FreedPiece& piece : freed) {
        give_piece(fork, make_key(piece.height_plates, piece.width, piece.depth, piece.colour_id));
    }
    return is_available(fork, make_key(wanted.height_plates, wanted.width, wanted.depth, wanted.colour_id)) ? 0 : 1;
}

bool is_hanging(const TieProblem& problem, std::size_t piece) {
    return problem.hanging.contains(static_cast<std::int64_t>(piece));
}

bool in_rest(const TieProblem& problem, std::size_t piece) {
    switch (problem.kind) {
        case IssueKind::LOOSE:
            return true;
        case IssueKind::FOOTING:
            return piece != problem.root;
        case IssueKind::WEAK:
            return problem.component.at(piece) == problem.main_component && !is_hanging(problem, piece);
    }
    return false;
}

numeric::PythonSet<std::int64_t> hanging_side(const Assembly& assembly, std::size_t root, std::size_t partner) {
    HangingWalk walk{.root = root, .partner = partner, .seen = {}, .stack = {root}};
    walk.seen.add(static_cast<std::int64_t>(root));
    while (!walk.stack.empty()) {
        const std::size_t piece = walk.stack.back();
        walk.stack.pop_back();
        visit_contacts(assembly, walk, piece);
    }
    return std::move(walk.seen);
}

std::vector<TieCandidate> tie_candidates(const TieProblem& problem, const Grid3D<std::uint8_t>* visible,
                                         int max_recolour) {
    std::vector<TieCandidate> candidates;
    for (const NeighbourPair& pair : neighbour_pairs(problem)) {
        std::ranges::move(pair_candidates(problem, pair, visible, max_recolour), std::back_inserter(candidates));
    }
    return candidates;
}

std::int64_t apply_candidate(Assembly& assembly, const TieCandidate& candidate) {
    if (candidate.kind == RepairKind::GROW) {
        static_cast<void>(assembly.grow(candidate.first, {
                                                             .x = candidate.rect.x,
                                                             .y = candidate.rect.y,
                                                             .width = candidate.rect.width,
                                                             .depth = candidate.rect.depth,
                                                         }));
        return 0;
    }
    if (!candidate.region.has_value()) {
        throw Error("a tie candidate has no region");
    }
    const std::size_t first = to_plates(assembly, {.piece = candidate.first, .z = candidate.z});
    const std::size_t second = to_plates(assembly, {.piece = candidate.second, .z = candidate.z});
    replace_pair(assembly, {first, second}, {.rect = candidate.rect, .colour_id = candidate.colour}, *candidate.region);
    return candidate.rank.at(1);
}

}  // namespace itb::packing
