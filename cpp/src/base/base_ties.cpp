#include "itb/base/base_ties.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

#include "itb/base/plane.hpp"
#include "itb/core/error.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/packing/layer_packer.hpp"

namespace itb::base {
namespace {

using packing::Rect;
using PieceCounts = std::map<int, int>;
using SeamEdges = std::map<std::pair<int, int>, std::vector<Edge>>;

constexpr int PLATE_HEIGHT_PLATES = 1;  // a tie is one plate high

/// Tells whether a cell is inside a rectangle.
/// @param rect the rectangle.
/// @param cell the cell.
/// @return true when it is inside.
[[nodiscard]] bool is_inside(const Rect& rect, const Cell& cell) {
    return rect.y <= cell.y && cell.y < rect.y + rect.depth && rect.x <= cell.x && cell.x < rect.x + rect.width;
}

/// Records the seam between a cell and one neighbour, when different upper pieces meet there.
/// @param upper_ids the index of the piece above each cell.
/// @param mask the cells of the layer.
/// @param edge the cell and its neighbour.
/// @param seams the seams found so far, extended.
void add_seam(const Plane<std::int32_t>& upper_ids, const Plane<std::uint8_t>& mask, const Edge& edge,
              SeamEdges& seams) {
    const Cell& next = edge.second;
    const bool is_on_mask = next.y < mask.rows() && next.x < mask.columns() && mask.at(next.y, next.x) != 0;
    const int first = upper_ids.at(edge.first.y, edge.first.x);
    const int second = is_on_mask ? upper_ids.at(next.y, next.x) : -1;
    if (first >= 0 && second >= 0 && first != second) {
        seams[{std::min(first, second), std::max(first, second)}].push_back(edge);
    }
}

/// Finds the pairs of different upper pieces that touch over cells of the mask.
/// @param upper_ids the index of the piece above each cell.
/// @param mask the cells of the layer.
/// @return the edges of every pair (lower index first).
[[nodiscard]] SeamEdges seam_edges(const Plane<std::int32_t>& upper_ids, const Plane<std::uint8_t>& mask) {
    SeamEdges seams;
    mask.for_each_cell([&](int y, int x) {
        if (mask.at(y, x) == 0) {
            return;
        }
        const Cell cell{.y = y, .x = x};
        add_seam(upper_ids, mask, {.first = cell, .second = {.y = y, .x = x + 1}}, seams);
        add_seam(upper_ids, mask, {.first = cell, .second = {.y = y + 1, .x = x}}, seams);
    });
    return seams;
}

/// Cuts the edges of a seam, sorted along the seam, into runs of `tie_every`.
/// @param edges the edges of one seam.
/// @param tie_every the run length.
/// @return the runs.
[[nodiscard]] std::vector<std::vector<Edge>> chunks(std::vector<Edge> edges, int tie_every) {
    std::ranges::sort(edges);
    std::vector<std::vector<Edge>> runs;
    const auto step = static_cast<std::size_t>(tie_every);
    for (std::size_t start = 0; start < edges.size(); start += step) {
        const std::size_t end = std::min(edges.size(), start + step);
        runs.emplace_back(edges.begin() + static_cast<std::ptrdiff_t>(start),
                          edges.begin() + static_cast<std::ptrdiff_t>(end));
    }
    return runs;
}

/// Counts the cells of each upper piece under a rectangle.
/// @param upper_ids the index of the piece above each cell.
/// @param rect the rectangle, inside the plane.
/// @return piece index to cell count, without -1.
[[nodiscard]] PieceCounts held_counts(const Plane<std::int32_t>& upper_ids, const Rect& rect) {
    PieceCounts held;
    upper_ids.for_each_position(rect, [&](int y, int x) {
        if (upper_ids.at(y, x) >= 0) {
            ++held[upper_ids.at(y, x)];
        }
    });
    return held;
}

/// Reads a count of a map, 0 for a missing key.
/// @param counts the map.
/// @param key the key.
/// @return the count.
[[nodiscard]] int count_of(const PieceCounts& counts, int key) {
    const auto found = counts.find(key);
    return found == counts.end() ? 0 : found->second;
}

/// Tells whether a rectangle satisfies a requirement.
/// @param requirement the requirement.
/// @param rect the rectangle.
/// @param held studs of each upper piece under the rectangle.
/// @param need studs of each upper piece a tie must hold.
/// @return true when it does.
[[nodiscard]] bool meets(const Requirement& requirement, const Rect& rect, const PieceCounts& held,
                         const PieceCounts& need) {
    if (requirement.kind == RequirementKind::FOOT) {
        return is_inside(rect, requirement.cell);
    }
    if (count_of(held, requirement.first_piece) < count_of(need, requirement.first_piece) ||
        count_of(held, requirement.second_piece) < count_of(need, requirement.second_piece)) {
        return false;
    }
    return std::ranges::any_of(requirement.edges, [&](const Edge& edge) {
        return is_inside(rect, edge.first) && is_inside(rect, edge.second);
    });
}

/// Finds the upper pieces and how many cells each has.
/// @param upper_ids the index of the piece above each cell.
/// @return piece index to cell count.
[[nodiscard]] PieceCounts piece_sizes(const Plane<std::int32_t>& upper_ids) {
    return held_counts(upper_ids, {.x = 0, .y = 0, .width = upper_ids.columns(), .depth = upper_ids.rows()});
}

/// Lists the indices of the requirements a rectangle satisfies.
/// @param reqs the requirements.
/// @param rect the rectangle.
/// @param held studs of each upper piece under the rectangle.
/// @param need studs of each upper piece a tie must hold.
/// @return the indices, ascending.
[[nodiscard]] std::vector<int> met_by(const std::vector<Requirement>& reqs, const Rect& rect, const PieceCounts& held,
                                      const PieceCounts& need) {
    std::vector<int> found;
    for (std::size_t i = 0; i < reqs.size(); ++i) {
        if (meets(reqs.at(i), rect, held, need)) {
            found.push_back(static_cast<int>(i));
        }
    }
    return found;
}

/// Gives an owned colour of an unused plate of a size.
/// @param stock the stock fork, or null.
/// @param size the plate size.
/// @return the colour with most pieces left, or nothing.
[[nodiscard]] std::optional<int> owned_colour(const Stock* stock, const Rect& size) {
    if (stock == nullptr) {
        return std::nullopt;
    }
    return any_owned_colour(*stock, make_key(PLATE_HEIGHT_PLATES, size.width, size.depth, 0));
}

/// The key that ranks a candidate in the greedy pass: open requirements met, owned, smaller piece.
using GreedyKey = std::tuple<int, bool, int>;

/// The cells no tie covers yet and the requirements no tie meets yet.
struct Cover {
    Plane<std::uint8_t> free;  ///< the cells no tie covers
    std::set<int> open;        ///< the requirements no tie meets
};

/// A candidate the greedy pass picked, and the colour it takes from the stock.
struct GreedyPick {
    const TieCandidate* candidate{nullptr};  ///< the candidate, null when none can be used
    std::optional<int> colour;               ///< the owned colour it takes
};

/// Rates a candidate for the greedy pass.
/// @param cover the free cells and open requirements.
/// @param supply where the ties come from.
/// @param candidate the candidate.
/// @return its key and owned colour, or nothing when it cannot be used.
[[nodiscard]] std::optional<std::pair<GreedyKey, std::optional<int>>> rate(const Cover& cover, const TieSupply& supply,
                                                                           const TieCandidate& candidate) {
    const int gain =
        static_cast<int>(std::ranges::count_if(candidate.meets, [&](int i) { return cover.open.contains(i); }));
    if (gain == 0 || !cover.free.is_full(candidate.rect)) {
        return std::nullopt;
    }
    const Rect& rect = candidate.rect;
    const std::optional<int> colour = owned_colour(supply.stock, rect);
    const std::pair<int, int> sides{std::max(rect.width, rect.depth), std::min(rect.width, rect.depth)};
    if (!colour.has_value() && !supply.buy_sizes.contains(sides)) {
        return std::nullopt;
    }
    return std::pair{GreedyKey{gain, colour.has_value(), -(rect.width * rect.depth)}, colour};
}

/// Picks the best usable candidate for the greedy pass.
/// @param cover the free cells and open requirements.
/// @param supply where the ties come from.
/// @param candidates the candidates, in order.
/// @return the best one (the first of equals), or an empty pick.
[[nodiscard]] GreedyPick best_pick(const Cover& cover, const TieSupply& supply,
                                   const std::vector<TieCandidate>& candidates) {
    GreedyPick best;
    std::optional<GreedyKey> best_key;
    for (const TieCandidate& candidate : candidates) {
        const auto rated = rate(cover, supply, candidate);
        if (rated.has_value() && (!best_key.has_value() || rated->first > *best_key)) {
            best = {.candidate = &candidate, .colour = rated->second};
            best_key = rated->first;
        }
    }
    return best;
}

/// Adds non-overlapping candidates: most open requirements met first, owned before bought, then the smaller piece.
/// @param cover the free cells and open requirements, changed in place.
/// @param supply where the ties come from.
/// @param candidates the candidates, in order.
/// @return the chosen ties.
[[nodiscard]] std::vector<ChosenTie> greedy(Cover& cover, const TieSupply& supply,
                                            const std::vector<TieCandidate>& candidates) {
    std::vector<ChosenTie> chosen;
    while (!cover.open.empty()) {
        const GreedyPick best = best_pick(cover, supply, candidates);
        if (best.candidate == nullptr) {
            return chosen;
        }
        const Rect& rect = best.candidate->rect;
        cover.free.fill(rect, 0);
        for (const int met : best.candidate->meets) {
            cover.open.erase(met);
        }
        if (supply.stock != nullptr && best.colour.has_value()) {
            take_piece(*supply.stock, make_key(PLATE_HEIGHT_PLATES, rect.width, rect.depth, *best.colour));
        }
        chosen.push_back({.candidate = *best.candidate, .colour = best.colour});
    }
    return chosen;
}

/// Works out what the chosen ties leave free and open.
/// @param mask the cells of the layer.
/// @param chosen the ties.
/// @param requirement_count how many requirements there are.
/// @return the free cells and open requirements.
[[nodiscard]] Cover cover_of(const Plane<std::uint8_t>& mask, const std::vector<ChosenTie>& chosen,
                             std::size_t requirement_count) {
    Cover cover{.free = mask, .open = {}};
    for (std::size_t i = 0; i < requirement_count; ++i) {
        cover.open.insert(static_cast<int>(i));
    }
    for (const ChosenTie& tie : chosen) {
        cover.free.fill(tie.candidate.rect, 0);
        for (const int met : tie.candidate.meets) {
            cover.open.erase(met);
        }
    }
    return cover;
}

/// The requirements and candidates of the repair pass, and what it has chosen so far.
struct TieSearch {
    const Plane<std::uint8_t>* mask{nullptr};         ///< the cells of the layer
    const std::vector<TieCandidate>* cands{nullptr};  ///< the candidates
    std::size_t requirement_count{0};                 ///< how many requirements there are
    const TieSupply* supply{nullptr};                 ///< where the ties come from
    std::vector<ChosenTie> chosen;                    ///< the ties so far
};

/// Tries one trial: the chosen ties without the one at `skipped`, re-covered by greedy passes.
/// @param search the search state.
/// @param skipped index of the tie to remove.
/// @param open_now the requirements open now.
/// @param trial_stock the stock fork of the trial, or null.
/// @return the trial's ties and the number of its open requirements.
[[nodiscard]] std::pair<std::vector<ChosenTie>, std::size_t> try_without(const TieSearch& search, std::size_t skipped,
                                                                         const std::set<int>& open_now,
                                                                         Stock* trial_stock) {
    std::vector<ChosenTie> trial = search.chosen;
    trial.erase(trial.begin() + static_cast<std::ptrdiff_t>(skipped));
    Cover cover = cover_of(*search.mask, trial, search.requirement_count);
    const TieSupply trial_supply{
        .stock = trial_stock,
        .buy_sizes = search.supply->buy_sizes,
        .fallback_colour = search.supply->fallback_colour,
    };
    std::vector<TieCandidate> blocked_first;
    std::ranges::copy_if(*search.cands, std::back_inserter(blocked_first), [&](const TieCandidate& candidate) {
        return std::ranges::any_of(candidate.meets, [&](int i) { return open_now.contains(i); });
    });
    std::ranges::move(greedy(cover, trial_supply, blocked_first), std::back_inserter(trial));
    std::ranges::move(greedy(cover, trial_supply, *search.cands), std::back_inserter(trial));
    return {std::move(trial), cover.open.size()};
}

/// Forks the stock for a trial that removes one tie, giving the removed plate back.
/// @param search the search state.
/// @param removed_index index of the tie to remove.
/// @return the fork; nothing without stock.
[[nodiscard]] std::optional<Stock> fork_without(const TieSearch& search, std::size_t removed_index) {
    std::optional<Stock> fork;
    if (search.supply->stock == nullptr) {
        return fork;
    }
    fork = *search.supply->stock;
    const ChosenTie& removed = search.chosen.at(removed_index);
    if (removed.colour.has_value()) {
        const Rect& rect = removed.candidate.rect;
        give_piece(*fork, make_key(PLATE_HEIGHT_PLATES, rect.width, rect.depth, *removed.colour));
    }
    return fork;
}

/// Keeps the pieces a kept trial used.
/// @param search the search state.
/// @param fork the trial's stock fork.
void keep_fork(const TieSearch& search, const std::optional<Stock>& fork) {
    if (fork.has_value()) {
        search.supply->stock->used = fork->used;
    }
}

/// Tries removing each chosen tie and re-covering what is open; keeps the first change that leaves fewer requirements
/// open (then fewer pieces).
/// @param search the search state, changed when a change is kept.
/// @param open_now the requirements open now.
/// @return true when a change was kept.
[[nodiscard]] bool improve_once(TieSearch& search, const std::set<int>& open_now) {
    for (std::size_t index = 0; index < search.chosen.size(); ++index) {
        std::optional<Stock> fork = fork_without(search, index);
        auto [trial, open_count] = try_without(search, index, open_now, fork.has_value() ? &*fork : nullptr);
        if (std::pair{open_count, trial.size()} < std::pair{open_now.size(), search.chosen.size()}) {
            search.chosen = std::move(trial);
            keep_fork(search, fork);
            return true;
        }
    }
    return false;
}

/// Repairs the greedy choice, which blocks itself when a big tie takes a cell a later seam needs.
/// @param search the search state, with the greedy ties in `chosen`.
/// @return the repaired ties.
[[nodiscard]] std::vector<ChosenTie> repair(TieSearch search) {
    while (true) {
        const std::set<int> open_now = cover_of(*search.mask, search.chosen, search.requirement_count).open;
        if (open_now.empty() || !improve_once(search, open_now)) {
            return search.chosen;
        }
    }
}

/// Adds a foot requirement for each distinct corner cell.
/// @param mask the cells of the layer.
/// @param found the requirements so far, extended.
void add_feet(const Plane<std::uint8_t>& mask, std::vector<Requirement>& found) {
    std::vector<Cell> seen;
    for (const Cell& cell : corner_cells(mask)) {
        if (std::ranges::find(seen, cell) == seen.end()) {
            seen.push_back(cell);
            found.push_back(
                {.kind = RequirementKind::FOOT, .edges = {}, .first_piece = -1, .second_piece = -1, .cell = cell});
        }
    }
}

/// Lists the places a size fits inside the mask, row by row.
/// @param mask the cells of the layer.
/// @param size the plate size.
/// @return the rectangles whose cells are all in the mask.
[[nodiscard]] std::vector<Rect> full_rects(const Plane<std::uint8_t>& mask, const Footprint& size) {
    std::vector<Rect> rects;
    const Rect starts{
        .x = 0,
        .y = 0,
        .width = mask.columns() - size.width_studs + 1,
        .depth = mask.rows() - size.depth_studs + 1,
    };
    mask.for_each_position(starts, [&](int y, int x) {
        const Rect rect{.x = x, .y = y, .width = size.width_studs, .depth = size.depth_studs};
        if (mask.is_full(rect)) {
            rects.push_back(rect);
        }
    });
    return rects;
}

/// The studs of each upper piece a tie must hold, strict and relaxed.
using NeedPair = std::pair<const PieceCounts*, const PieceCounts*>;

/// Adds the strict and relaxed candidates of one rectangle.
/// @param upper_ids the index of the piece above each cell.
/// @param reqs the requirements.
/// @param rect the rectangle, inside the mask.
/// @param needs the strict and relaxed studs each upper piece must have under a tie.
/// @param found the candidates so far, extended.
void add_candidates(const Plane<std::int32_t>& upper_ids, const std::vector<Requirement>& reqs, const Rect& rect,
                    const NeedPair& needs, TieCandidates& found) {
    const PieceCounts held = held_counts(upper_ids, rect);
    std::vector<int> strict = met_by(reqs, rect, held, *needs.first);
    std::vector<int> relaxed = met_by(reqs, rect, held, *needs.second);
    if (!strict.empty()) {
        found.strict.push_back({.rect = rect, .meets = std::move(strict)});
    }
    if (!relaxed.empty()) {
        found.relaxed.push_back({.rect = rect, .meets = std::move(relaxed)});
    }
}

/// Lists the cells of a mask, row by row.
/// @param mask the cells of the layer.
/// @return the cells that are set.
[[nodiscard]] std::vector<Cell> outline_cells(const Plane<std::uint8_t>& mask) {
    std::vector<Cell> cells;
    mask.for_each_cell([&](int y, int x) {
        if (mask.at(y, x) != 0) {
            cells.push_back({.y = y, .x = x});
        }
    });
    return cells;
}

/// Finds the cell nearest a point, the first of equals.
/// @param cells the cells, not empty.
/// @param corner the point.
/// @return the nearest cell.
[[nodiscard]] Cell nearest_cell(const std::vector<Cell>& cells, const Cell& corner) {
    const auto distance = [&](const Cell& cell) { return std::abs(cell.y - corner.y) + std::abs(cell.x - corner.x); };
    return *std::ranges::min_element(
        cells, [&](const Cell& left, const Cell& right) { return distance(left) < distance(right); });
}

}  // namespace

std::vector<Cell> corner_cells(const Plane<std::uint8_t>& mask) {
    const std::vector<Cell> cells = outline_cells(mask);
    if (cells.empty()) {
        throw Error("the tie layer has no cells");
    }
    const auto [low_y, high_y] = std::ranges::minmax(cells, {}, &Cell::y);
    const auto [low_x, high_x] = std::ranges::minmax(cells, {}, &Cell::x);
    std::vector<Cell> corners;
    for (const int corner_y : {low_y.y, high_y.y}) {
        for (const int corner_x : {low_x.x, high_x.x}) {
            corners.push_back(nearest_cell(cells, {.y = corner_y, .x = corner_x}));
        }
    }
    return corners;
}

std::vector<Requirement> requirements(const Plane<std::int32_t>& upper_ids, const Plane<std::uint8_t>& mask,
                                      int tie_every, bool with_feet) {
    std::vector<Requirement> found;
    for (const auto& [pieces, edges] : seam_edges(upper_ids, mask)) {
        for (std::vector<Edge>& run : chunks(edges, tie_every)) {
            found.push_back({
                .kind = RequirementKind::SEAM,
                .edges = std::move(run),
                .first_piece = pieces.first,
                .second_piece = pieces.second,
                .cell = {},
            });
        }
    }
    if (with_feet) {
        add_feet(mask, found);
    }
    return found;
}

TieCandidates tie_candidates(const Plane<std::uint8_t>& mask, const Plane<std::int32_t>& upper_ids,
                             const std::vector<Footprint>& sizes, const std::vector<Requirement>& reqs, int min_studs) {
    PieceCounts strict_need = piece_sizes(upper_ids);
    PieceCounts relaxed_need = strict_need;
    for (auto& [piece, studs] : strict_need) {
        studs = std::min(min_studs, studs);
    }
    for (auto& [piece, studs] : relaxed_need) {
        studs = 1;
    }
    TieCandidates found;
    for (const Footprint& size : sizes) {
        for (const Rect& rect : full_rects(mask, size)) {
            add_candidates(upper_ids, reqs, rect, {&strict_need, &relaxed_need}, found);
        }
    }
    return found;
}

ChosenTies choose_ties(const Plane<std::uint8_t>& mask, const TieCandidates& candidates, std::size_t requirement_count,
                       const TieSupply& supply) {
    Cover cover = cover_of(mask, {}, requirement_count);
    std::vector<ChosenTie> chosen = greedy(cover, supply, candidates.strict);
    chosen = repair({
        .mask = &mask,
        .cands = &candidates.strict,
        .requirement_count = requirement_count,
        .supply = &supply,
        .chosen = std::move(chosen),
    });
    cover = cover_of(mask, chosen, requirement_count);
    std::ranges::move(greedy(cover, supply, candidates.relaxed), std::back_inserter(chosen));
    return {.ties = std::move(chosen), .open = {cover.open.begin(), cover.open.end()}};
}

}  // namespace itb::base
