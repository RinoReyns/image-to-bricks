// itb::packing::repair, sample_tilings and itb::numeric::PythonSet against image_to_bricks/packing/tie_repair.py
// `repair` (without the 1x1 clean-up of P5.4), joint_retile.py `sample_tilings` and CPython's set order, for the cases
// of cpp/tools/parity/tie_repair_fixtures.py (parity_data/tie_repair/). A golden case names the golden pack and
// stock.csv: this test packs the figure from the golden pack (as the placement parity test checks), adds the stand's
// stored pieces and repairs them; a drawn scene stores its cells and pieces. Everything is exact (PLAN.md 4.2.1, "P5
// packing"): the pieces as a set and in their order, the grid, the counts, the dropped pieces, the merges, the scores
// and the stock's used pieces.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/numeric/python_set.hpp"
#include "itb/packing/joint_retile.hpp"
#include "itb/packing/layer_packer.hpp"
#include "itb/packing/placement.hpp"
#include "itb/packing/standard_sizes.hpp"
#include "itb/packing/structural_score.hpp"
#include "itb/packing/tie_repair.hpp"
#include "parity/fixture.hpp"
#include "parity/grid_checks.hpp"
#include "parity/packing_checks.hpp"

namespace {

using itb::parity::expect_zero_metric;
using itb::parity::Fixture;
using itb::parity::VoxelCheck;
using Json = nlohmann::json;
using PieceRow = std::array<std::int32_t, 7>;   // x, y, z, width, depth, height, colour
using TilingRow = std::array<std::int32_t, 5>;  // tiling number, x, y, width, depth
using Pair = std::array<std::int64_t, 2>;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view TIE_REPAIR_FOLDER = "tie_repair";
constexpr std::string_view REPAIR_FUNCTION = "image_to_bricks.packing.tie_repair.repair, without cleanup_small";
constexpr std::string_view TILINGS_FUNCTION = "image_to_bricks.packing.joint_retile.sample_tilings";
constexpr std::string_view SET_ORDER_FUNCTION = "iteration order of a CPython set (set.add, then set(frozenset(...)))";
constexpr std::size_t MINIMUM_CASES = 20;
constexpr std::size_t TILINGS_WANTED = 400;  // RETILE_SAMPLES of the fixture writer

/// Pieces as rows.
/// @param bricks the pieces.
/// @return one row per piece.
std::vector<PieceRow> piece_rows(const std::vector<itb::PlacedBrick>& bricks) {
    std::vector<PieceRow> rows;
    rows.reserve(bricks.size());
    for (const itb::PlacedBrick& brick : bricks) {
        rows.push_back({brick.x, brick.y, brick.z, brick.w, brick.d, brick.h_plates, brick.colour});
    }
    return rows;
}

/// Pieces from rows.
/// @param rows the rows.
/// @return the pieces.
std::vector<itb::PlacedBrick> pieces_of(const std::vector<PieceRow>& rows) {
    std::vector<itb::PlacedBrick> pieces;
    pieces.reserve(rows.size());
    for (const PieceRow& row : rows) {
        pieces.push_back({
            .x = row.at(0),
            .y = row.at(1),
            .z = row.at(2),
            .w = row.at(3),
            .d = row.at(4),
            .h_plates = row.at(5),
            .colour = row.at(6),
        });
    }
    return pieces;
}

/// Sets a piece's cells of a grid.
/// @param cells [z, y, x] cells in C order.
/// @param shape their shape.
/// @param piece the piece.
/// @param value the value.
void set_cells(std::vector<std::uint8_t>& cells, const itb::GridShape& shape, const itb::PlacedBrick& piece,
               std::uint8_t value) {
    for (int z = piece.z; z < piece.z + piece.h_plates; ++z) {
        for (int y = piece.y; y < piece.y + piece.d; ++y) {
            const auto start = itb::ravel_index(
                {
                    .z = static_cast<std::size_t>(z),
                    .y = static_cast<std::size_t>(y),
                    .x = static_cast<std::size_t>(piece.x),
                },
                shape);
            std::fill_n(cells.begin() + static_cast<std::ptrdiff_t>(start), piece.w, value);
        }
    }
}

/// Python's grid after repair, which the fixture does not store: the input grid without the dropped pieces' cells
/// and with the cells of the pieces after repair (tie_repair_fixtures.py `repaired_grid`).
/// @param fixture the case, with Python's pieces after repair and dropped pieces.
/// @param grid the input grid.
/// @return the grid.
itb::Grid3D<std::uint8_t> repaired_grid(const Fixture& fixture, const itb::Grid3D<std::uint8_t>& grid) {
    std::vector<std::uint8_t> cells(grid.values().begin(), grid.values().end());
    for (const itb::PlacedBrick& piece :
         pieces_of(fixture.read_rows<std::int32_t, 7>(fixture.output().at("dropped")))) {
        set_cells(cells, grid.shape(), piece, 0);
    }
    for (const itb::PlacedBrick& piece : pieces_of(fixture.read_rows<std::int32_t, 7>(fixture.output().at("pieces")))) {
        set_cells(cells, grid.shape(), piece, 1);
    }
    return {grid.shape(), std::move(cells)};
}

/// A score as a list.
/// @param score the score.
/// @return its five fields.
std::vector<std::int64_t> score_values(const itb::packing::StructuralScore& score) {
    return {
        static_cast<std::int64_t>(score.loose_pieces), static_cast<std::int64_t>(score.loose_groups),
        static_cast<std::int64_t>(score.weak_joints),  static_cast<std::int64_t>(score.weak_joint_pieces),
        static_cast<std::int64_t>(score.footings),
    };
}

/// Prints and expects that two lists are equal place by place.
/// @param check the phase and case.
/// @param what what is compared.
/// @param expected the reference values.
/// @param actual the values of the C++ code.
/// @tparam Value a value type with ==.
template <typename Value>
void expect_same_list(const VoxelCheck& check, std::string_view what, const std::vector<Value>& expected,
                      const std::vector<Value>& actual) {
    expect_zero_metric(check, what, "values differing", itb::parity::count_out_of_order(expected, actual));
}

/// The repair of a case: the target, the pieces, the options and the stock.
struct CaseRepair {
    itb::packing::RepairTarget target;     ///< the cells
    std::vector<itb::PlacedBrick> bricks;  ///< figure pieces, then the stand's
    itb::RepairOptions options;            ///< the build's repair options with the case's switches
    std::optional<itb::Stock> stock;       ///< the ledger the repair starts from
};

/// The retile box of a case, if any.
/// @param inputs the case's inputs.
/// @return the box (z0, z1, y0, y1, x0, x1 in the grid).
std::optional<itb::Box> retile_box(const Json& inputs) {
    if (!inputs.contains("retile_box")) {
        return std::nullopt;
    }
    const auto ends = inputs.at("retile_box").get<std::array<int, 6>>();
    return itb::Box{
        .z = {.start = ends.at(0), .stop = ends.at(1)},
        .y = {.start = ends.at(2), .stop = ends.at(3)},
        .x = {.start = ends.at(4), .stop = ends.at(5)},
    };
}

/// The figure pieces of a golden build, packed in C++ from its golden pack with its own stock.
/// @param golden the golden packing stage.
/// @return the pieces.
std::vector<itb::PlacedBrick> golden_figure(const itb::parity::GoldenPlacement& golden) {
    const Json& stage_inputs = golden.stage.inputs();
    std::optional<itb::Stock> stock;
    if (stage_inputs.contains("stock") && !stage_inputs.at("stock").is_null()) {
        stock = itb::parity::load_public_stock("stock.csv");
    }
    return itb::packing::pack_figure(golden.cells, golden.options, stock.has_value() ? &*stock : nullptr)
        .packer.bricks();
}

/// The repair of a drawn scene: its stored cells and pieces, default options but the case's hang_min.
/// @param fixture the case.
/// @return its inputs, without the stock.
CaseRepair read_scene_repair(const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    CaseRepair repair{
        .target =
            {
                .grid = fixture.read_grid<std::uint8_t>(inputs.at("grid")),
                .visible = fixture.read_grid<std::uint8_t>(inputs.at("visible")),
                .fill = fixture.read_grid<std::uint8_t>(inputs.at("fill")),
                .base_layers = inputs.at("base_layers").get<int>(),
                .retile_box = std::nullopt,
            },
        .bricks = pieces_of(fixture.read_rows<std::int32_t, 7>(inputs.at("pieces"))),
        .options = {},
        .stock = std::nullopt,
    };
    repair.options.tie_min_hanging_pieces = inputs.at("tie_min_hanging_pieces").get<int>();
    return repair;
}

/// The repair of a golden case: the figure packed from the golden pack, the stand's stored pieces.
/// @param fixture the case.
/// @return its inputs, without the stock.
CaseRepair read_golden_repair(const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    const itb::parity::GoldenPlacement golden =
        itb::parity::read_golden_placement(inputs.at("golden_case").get<std::string>());
    const bool is_figure_only = inputs.value("figure_only", false);
    CaseRepair repair{
        .target =
            {
                .grid = golden.cells.grid,
                .visible = is_figure_only ? std::nullopt : golden.cells.visible,
                .fill = is_figure_only ? std::nullopt : golden.cells.fill,
                .base_layers = golden.cells.base_layers,
                .retile_box = retile_box(inputs),
            },
        .bricks = golden_figure(golden),
        .options = golden.options.repair,
        .stock = std::nullopt,
    };
    if (inputs.contains("stand_pieces")) {
        const std::vector<itb::PlacedBrick> stand =
            pieces_of(fixture.read_rows<std::int32_t, 7>(inputs.at("stand_pieces")));
        repair.bricks.insert(repair.bricks.end(), stand.begin(), stand.end());
    }
    repair.options.cleanup_small = false;
    repair.options.tie_min_hanging_pieces =
        inputs.value("tie_min_hanging_pieces", repair.options.tie_min_hanging_pieces);
    repair.options.tie_repair = inputs.value("tie_repair", repair.options.tie_repair);
    return repair;
}

/// The repair a case runs: a drawn scene or a golden case, with its stock.
/// @param fixture the case.
/// @return its inputs.
CaseRepair read_repair(const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    CaseRepair repair = inputs.contains("golden_case") ? read_golden_repair(fixture) : read_scene_repair(fixture);
    if (inputs.contains("stock_file")) {
        repair.stock = itb::parity::load_public_stock(inputs.at("stock_file").get<std::string>());
        repair.stock->used = itb::parity::read_ledger(fixture, inputs.at("used"));
    }
    return repair;
}

/// Checks one golden repair.
/// @param check the phase and case.
/// @param fixture the case.
void check_repair(const VoxelCheck& check, const Fixture& fixture) {
    CaseRepair repair = read_repair(fixture);
    const itb::packing::RepairResult result = itb::packing::repair(repair.target, repair.bricks, repair.options,
                                                                   repair.stock.has_value() ? &*repair.stock : nullptr);
    const Json& output = fixture.output();
    itb::parity::expect_same_rows(check, "pieces after repair", fixture.read_rows<std::int32_t, 7>(output.at("pieces")),
                                  piece_rows(result.bricks));
    itb::parity::check_cells(check, "filled cells after repair", repaired_grid(fixture, repair.target.grid),
                             result.grid);
    const itb::packing::RepairCounts& counts = result.counts;
    expect_same_list(check, "ties, growths, recoloured cells, re-tilings",
                     output.at("counts").get<std::vector<std::int64_t>>(),
                     std::vector<std::int64_t>{counts.ties, counts.grown, counts.recoloured, counts.retiles});
    itb::parity::expect_same_rows(check, "floating pieces removed",
                                  fixture.read_rows<std::int32_t, 7>(output.at("dropped")), piece_rows(result.dropped));
    expect_same_list(check, "stacks of 3 plates merged",
                     std::vector<std::int64_t>{output.at("merged").get<std::int64_t>()},
                     std::vector<std::int64_t>{result.merged});
    expect_same_list(check, "score before repair", output.at("before").get<std::vector<std::int64_t>>(),
                     score_values(result.before));
    expect_same_list(check, "score after repair", output.at("after").get<std::vector<std::int64_t>>(),
                     score_values(result.after));
    if (repair.stock.has_value()) {
        expect_zero_metric(
            check, "used pieces of the stock after repair", "entries differing",
            itb::parity::count_differing_entries(itb::parity::read_ledger(fixture, fixture.inputs_after().at("used")),
                                                 repair.stock->used));
    }
}

/// Checks one case of sample_tilings.
/// @param check the phase and case.
/// @param fixture the case.
void check_tilings(const VoxelCheck& check, const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    std::vector<itb::packing::Stud> cells;
    for (const auto& row : fixture.read_rows<std::int32_t, 2>(inputs.at("cells"))) {
        cells.push_back({.x = row.at(0), .y = row.at(1)});
    }
    std::vector<itb::Footprint> sizes = itb::packing::standard_sizes();
    if (inputs.contains("stock_file")) {
        sizes = itb::sizes_with(itb::parity::load_public_stock(inputs.at("stock_file").get<std::string>()), sizes);
    }
    std::vector<TilingRow> actual;
    const std::vector<itb::packing::Tiling> tilings =
        itb::packing::sample_tilings(cells, sizes, {.count = TILINGS_WANTED});
    for (std::size_t number = 0; number < tilings.size(); ++number) {
        for (const itb::packing::Rect& rect : tilings.at(number)) {
            actual.push_back({static_cast<std::int32_t>(number), rect.x, rect.y, rect.width, rect.depth});
        }
    }
    expect_same_list(check, "rectangles of the tilings", fixture.read_rows<std::int32_t, 5>(fixture.output()), actual);
}

/// The items of the drawn sets in CPython's order, set by set: as added, then as copied.
/// @param segments the values of each set, in the order they were added.
/// @tparam Key the item type.
/// @return the orders of the sets, then of their copies, each set after the other.
template <typename Key>
std::array<std::vector<Key>, 2> set_orders(const std::vector<std::vector<Key>>& segments) {
    std::array<std::vector<Key>, 2> orders;
    for (const std::vector<Key>& segment : segments) {
        itb::numeric::PythonSet<Key> set;
        for (const Key& key : segment) {
            set.add(key);
        }
        const std::vector<Key> order = set.in_order();
        const std::vector<Key> copy_order = itb::numeric::PythonSet<Key>::copy_of(set).in_order();
        orders.at(0).insert(orders.at(0).end(), order.begin(), order.end());
        orders.at(1).insert(orders.at(1).end(), copy_order.begin(), copy_order.end());
    }
    return orders;
}

/// Splits values into consecutive segments.
/// @param values the values.
/// @param lengths the length of each segment.
/// @tparam Key the item type.
/// @return the segments.
template <typename Key>
std::vector<std::vector<Key>> segments_of(const std::vector<Key>& values, const std::vector<std::int32_t>& lengths) {
    std::vector<std::vector<Key>> segments;
    std::size_t start = 0;
    for (const std::int32_t length : lengths) {
        const auto end = start + static_cast<std::size_t>(length);
        segments.emplace_back(values.begin() + static_cast<std::ptrdiff_t>(start),
                              values.begin() + static_cast<std::ptrdiff_t>(end));
        start = end;
    }
    return segments;
}

/// Checks the set orders of one case (sets of ints or of pairs).
/// @param check the phase and case.
/// @param fixture the case.
void check_set_order(const VoxelCheck& check, const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    const Json& output = fixture.output();
    const std::vector<std::int32_t> lengths = fixture.read_vector<std::int32_t>(inputs.at("lengths"));
    if (fixture.read_array<std::int64_t>(inputs.at("values")).shape.size() == 1) {
        const auto orders = set_orders(segments_of(fixture.read_vector<std::int64_t>(inputs.at("values")), lengths));
        expect_same_list(check, "items of the sets", fixture.read_vector<std::int64_t>(output.at("order")),
                         orders.at(0));
        expect_same_list(check, "items of the copied sets", fixture.read_vector<std::int64_t>(output.at("copy_order")),
                         orders.at(1));
        return;
    }
    const auto orders = set_orders(segments_of(fixture.read_rows<std::int64_t, 2>(inputs.at("values")), lengths));
    expect_same_list(check, "items of the sets", fixture.read_rows<std::int64_t, 2>(output.at("order")), orders.at(0));
    expect_same_list(check, "items of the copied sets", fixture.read_rows<std::int64_t, 2>(output.at("copy_order")),
                     orders.at(1));
}

/// Checks one case by its function.
/// @param check the phase and case.
/// @param fixture the case.
void check_case(const VoxelCheck& check, const Fixture& fixture) {
    const std::string function = fixture.function();
    if (function == REPAIR_FUNCTION) {
        check_repair(check, fixture);
    } else if (function == TILINGS_FUNCTION) {
        check_tilings(check, fixture);
    } else {
        ASSERT_EQ(function, SET_ORDER_FUNCTION) << check.case_name;
        check_set_order(check, fixture);
    }
}

TEST(TieRepairFixture, EveryCaseGivesPythonsResult) {
    const std::filesystem::path folder = std::filesystem::path(PARITY_DATA_DIR) / TIE_REPAIR_FOLDER;
    const std::vector<std::string> case_names = Fixture::case_names(folder);
    EXPECT_GE(case_names.size(), MINIMUM_CASES);
    for (const std::string& case_name : case_names) {
        const Fixture fixture(folder, case_name);
        const VoxelCheck check{.phase = itb::parity::PACKING_PHASE, .case_name = case_name};
        check_case(check, fixture);
    }
}

}  // namespace
