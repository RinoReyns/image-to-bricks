#include "itb/mesh/reconnect.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/numeric/label.hpp"
#include "itb/numeric/structure.hpp"

namespace itb::mesh {
namespace {

constexpr std::size_t MIN_PIECES_TO_JOIN = 2;
constexpr std::size_t NO_PARENT = std::numeric_limits<std::size_t>::max();

/// Python's FACE_STEPS: the six face neighbours in the order the search tries them. GridIndex z, y, x hold the
/// axes 0, 1, 2 of the [x, y, z] grid.
constexpr auto FACE_STEPS = std::to_array<numeric::CellOffset>({
    {.z = 1, .y = 0, .x = 0},
    {.z = -1, .y = 0, .x = 0},
    {.z = 0, .y = 1, .x = 0},
    {.z = 0, .y = -1, .x = 0},
    {.z = 0, .y = 0, .x = 1},
    {.z = 0, .y = 0, .x = -1},
});

/// The cells of each piece of `allowed`, in C order: entry label - 1 holds the places of the cells of that label.
std::vector<std::vector<std::size_t>> cells_by_region(const numeric::LabelledRegions& regions) {
    std::vector<std::vector<std::size_t>> cells(static_cast<std::size_t>(regions.count));
    const std::span<const std::int32_t> labels = regions.labels.values();
    for (std::size_t offset = 0; offset < labels.size(); ++offset) {
        const std::int32_t region = labels.subspan(offset, 1).front();
        if (region != 0) {
            cells.at(static_cast<std::size_t>(region) - 1).push_back(offset);
        }
    }
    return cells;
}

/// The number of cells of each piece; entry 0 counts the cells outside every piece.
std::vector<std::size_t> count_cells_by_piece(const numeric::LabelledRegions& pieces) {
    std::vector<std::size_t> sizes(static_cast<std::size_t>(pieces.count) + 1, 0);
    for (const std::int32_t piece : pieces.labels.values()) {
        ++sizes.at(static_cast<std::size_t>(piece));
    }
    return sizes;
}

/// The pieces that have a cell among `region_cells`, in increasing order (numpy's `unique`).
std::vector<std::size_t> pieces_in_region(const std::vector<std::size_t>& region_cells,
                                          const numeric::LabelledRegions& pieces) {
    std::vector<std::uint8_t> is_present(static_cast<std::size_t>(pieces.count) + 1, 0);
    for (const std::size_t offset : region_cells) {
        is_present.at(static_cast<std::size_t>(pieces.labels.values().subspan(offset, 1).front())) = 1;
    }
    std::vector<std::size_t> present;
    present.reserve(is_present.size());
    for (std::size_t piece = 1; piece < is_present.size(); ++piece) {
        if (is_present.at(piece) != 0) {
            present.push_back(piece);
        }
    }
    return present;
}

/// Python's `max((size, label) for label in pieces)[1]`: the biggest piece, the higher label on a tie.
std::size_t biggest_piece(const std::vector<std::size_t>& candidates, const numeric::LabelledRegions& pieces) {
    const std::vector<std::size_t> sizes = count_cells_by_piece(pieces);
    std::size_t biggest = candidates.front();
    for (const std::size_t piece : candidates) {
        if (sizes.at(piece) >= sizes.at(biggest)) {
            biggest = piece;
        }
    }
    return biggest;
}

/// What the search of one join works on: the piece of `allowed` it may step into, where it starts and what it looks
/// for.
struct JoinSearch {
    const numeric::LabelledRegions* regions{nullptr};  ///< the pieces of `allowed`
    std::int32_t region{0};                            ///< the piece of `allowed` that the path may use
    const numeric::LabelledRegions* pieces{nullptr};   ///< the pieces of the kept cells
    std::size_t source_piece{0};                       ///< the piece the search starts from
    std::vector<std::uint8_t> is_target_piece;         ///< 1 for a piece the search looks for, by label
};

/// The place of the neighbour of a cell, or nothing when it lies outside the grid.
std::optional<std::size_t> neighbour_offset(std::size_t offset, const numeric::CellOffset& step,
                                            const GridShape& shape) {
    const std::optional<GridIndex> neighbour = numeric::offset_cell(unravel_index(offset, shape), step, shape);
    if (!neighbour.has_value()) {
        return std::nullopt;
    }
    return ravel_index(*neighbour, shape);
}

/// The cells from the hit target back to (not including) the source, as Python's `_path_to_target` builds it.
std::vector<std::size_t> trace_back(std::size_t hit, const std::vector<std::size_t>& parent_by_cell) {
    std::vector<std::size_t> path;
    for (std::size_t cell = hit; parent_by_cell.at(cell) != NO_PARENT; cell = parent_by_cell.at(cell)) {
        path.push_back(cell);
    }
    return path;
}

/// The cells of the source piece in C order (numpy's `argwhere`), the first cells of the search.
std::vector<std::size_t> source_cells(const JoinSearch& search) {
    std::vector<std::size_t> cells;
    const std::span<const std::int32_t> labels = search.pieces->labels.values();
    cells.reserve(labels.size());
    for (std::size_t offset = 0; offset < labels.size(); ++offset) {
        if (std::cmp_equal(labels.subspan(offset, 1).front(), search.source_piece)) {
            cells.push_back(offset);
        }
    }
    return cells;
}

/// What the breadth-first search has seen so far.
struct SearchState {
    std::vector<std::uint8_t> is_seen;        ///< 1 for a cell the search reached (the source cells from the start)
    std::vector<std::size_t> parent_by_cell;  ///< the cell each reached cell was reached from; NO_PARENT for others
    std::vector<std::size_t> next_cells;      ///< the cells to step from in the next round, in the order reached
};

/// Whether the search may step into a cell of the grid: not seen yet and in the region.
bool can_enter(const JoinSearch& search, const SearchState& state, std::size_t cell) {
    return state.is_seen.at(cell) == 0 && search.regions->labels.values().subspan(cell, 1).front() == search.region;
}

/// One cell of the current round: steps to its neighbours in FACE_STEPS order; the target cell reached, if any.
std::optional<std::size_t> step_from(const JoinSearch& search, SearchState& state, std::size_t cell) {
    const GridShape& shape = search.pieces->labels.shape();
    for (const numeric::CellOffset& step : FACE_STEPS) {
        const std::optional<std::size_t> neighbour = neighbour_offset(cell, step, shape);
        if (!neighbour.has_value() || !can_enter(search, state, *neighbour)) {
            continue;
        }
        state.is_seen.at(*neighbour) = 1;
        state.parent_by_cell.at(*neighbour) = cell;
        const auto piece = static_cast<std::size_t>(search.pieces->labels.values().subspan(*neighbour, 1).front());
        if (search.is_target_piece.at(piece) != 0) {
            return neighbour;
        }
        state.next_cells.push_back(*neighbour);
    }
    return std::nullopt;
}

/// One round of the search: steps from every current cell in turn; the first target cell reached, if any.
std::optional<std::size_t> step_round(const JoinSearch& search, SearchState& state,
                                      const std::vector<std::size_t>& current) {
    for (const std::size_t cell : current) {
        const std::optional<std::size_t> hit = step_from(search, state, cell);
        if (hit.has_value()) {
            return hit;
        }
    }
    return std::nullopt;
}

/// The state at the start of a search: the source cells seen, no cell reached yet.
SearchState start_search(const JoinSearch& search, const std::vector<std::size_t>& sources) {
    const std::size_t cell_count = search.pieces->labels.values().size();
    SearchState state{
        .is_seen = std::vector<std::uint8_t>(cell_count, 0),
        .parent_by_cell = std::vector<std::size_t>(cell_count, NO_PARENT),
        .next_cells = {},
    };
    for (const std::size_t cell : sources) {
        state.is_seen.at(cell) = 1;
    }
    return state;
}

/// Python's `_path_to_target`: breadth-first steps from the source piece through the region until a target cell is
/// reached; the path cells, or nothing when no target is reachable.
std::optional<std::vector<std::size_t>> find_path(const JoinSearch& search) {
    std::vector<std::size_t> current = source_cells(search);
    SearchState state = start_search(search, current);
    while (!current.empty()) {
        const std::optional<std::size_t> hit = step_round(search, state, current);
        if (hit.has_value()) {
            return trace_back(*hit, state.parent_by_cell);
        }
        current = std::exchange(state.next_cells, {});
    }
    return std::nullopt;
}

/// The search that joins the biggest of `candidates` to the others within one piece of `allowed`.
JoinSearch make_join_search(const numeric::LabelledRegions& regions, std::int32_t region,
                            const numeric::LabelledRegions& pieces, const std::vector<std::size_t>& candidates) {
    JoinSearch search{
        .regions = &regions,
        .region = region,
        .pieces = &pieces,
        .source_piece = biggest_piece(candidates, pieces),
        .is_target_piece = std::vector<std::uint8_t>(static_cast<std::size_t>(pieces.count) + 1, 0),
    };
    for (const std::size_t piece : candidates) {
        search.is_target_piece.at(piece) = piece == search.source_piece ? 0 : 1;
    }
    return search;
}

/// Python's `_join_two_pieces`: in the first piece of `allowed` that holds several kept pieces, joins the biggest of
/// them to the nearest other one (cells added to `kept_values`). True when a join was made.
bool join_two_pieces(std::vector<std::uint8_t>& kept_values, const numeric::LabelledRegions& pieces,
                     const numeric::LabelledRegions& regions,
                     const std::vector<std::vector<std::size_t>>& cells_of_regions) {
    for (std::size_t region_index = 0; region_index < cells_of_regions.size(); ++region_index) {
        const std::vector<std::size_t> candidates = pieces_in_region(cells_of_regions.at(region_index), pieces);
        if (candidates.size() < MIN_PIECES_TO_JOIN) {
            continue;
        }
        const auto region = static_cast<std::int32_t>(region_index + 1);
        const std::optional<std::vector<std::size_t>> path =
            find_path(make_join_search(regions, region, pieces, candidates));
        if (!path.has_value()) {
            continue;
        }
        for (const std::size_t cell : *path) {
            kept_values.at(cell) = 1;
        }
        return true;
    }
    return false;
}

}  // namespace

Grid3D<std::uint8_t> reconnect_pieces(const Grid3D<std::uint8_t>& kept, const Grid3D<std::uint8_t>& allowed) {
    if (!(kept.shape() == allowed.shape())) {
        throw Error(std::format("cannot reconnect {} x {} x {} cells through a grid of {} x {} x {} cells",
                                kept.shape().layers, kept.shape().rows, kept.shape().columns, allowed.shape().layers,
                                allowed.shape().rows, allowed.shape().columns));
    }
    const numeric::Structure face = numeric::face_structure_3d();
    const numeric::LabelledRegions regions = numeric::label(allowed, face);
    const std::vector<std::vector<std::size_t>> cells_of_regions = cells_by_region(regions);
    std::vector<std::uint8_t> kept_values(kept.values().begin(), kept.values().end());
    for (std::size_t round = 0; round < MAX_RECONNECT_ROUNDS; ++round) {
        const numeric::LabelledRegions pieces = numeric::label(Grid3D<std::uint8_t>(kept.shape(), kept_values), face);
        if (pieces.count <= 1 || !join_two_pieces(kept_values, pieces, regions, cells_of_regions)) {
            break;
        }
    }
    return {kept.shape(), std::move(kept_values)};
}

}  // namespace itb::mesh
