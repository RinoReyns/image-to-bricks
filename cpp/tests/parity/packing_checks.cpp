#include "parity/packing_checks.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>
#include <string_view>
#include <utility>

#include "itb/core/options.hpp"
#include "itb/core/ordered_counter.hpp"
#include "itb/core/stock.hpp"
#include "itb/packing/placement.hpp"
#include "parity/fixture.hpp"
#include "parity/golden_build.hpp"
#include "parity/grid_checks.hpp"
#include "parity/metric.hpp"
#include "parity/options_json.hpp"

namespace itb::parity {
namespace {

constexpr std::string_view TEST_DATA_DIR = ITB_TEST_DATA_DIR;
constexpr std::size_t KEY_FIELDS = 4;
constexpr std::size_t L_KEY_FIELDS = 2;  // height, colour
constexpr std::string_view PLACEMENT_STAGE = "optimize_brick_placement";

}  // namespace

void expect_zero_metric(const VoxelCheck& check, std::string_view what, std::string_view metric, std::size_t value) {
    print_metric_line({
        .phase = check.phase,
        .case_name = check.case_name,
        .what = what,
        .metric = metric,
        .value = static_cast<double>(value),
        .tolerance = 0.0,
    });
    EXPECT_EQ(value, 0U) << check.case_name << ": " << what << ", " << metric;
}

OrderedCounter<PieceKey> read_ledger(const Fixture& fixture, const nlohmann::json& entry) {
    OrderedCounter<PieceKey> ledger;
    for (const std::array<std::int64_t, KEY_FIELDS + 1>& row : fixture.read_rows<std::int64_t, KEY_FIELDS + 1>(entry)) {
        ledger.add(
            {
                .height_plates = static_cast<int>(row.at(0)),
                .long_side_studs = static_cast<int>(row.at(1)),
                .short_side_studs = static_cast<int>(row.at(2)),
                .colour_id = static_cast<int>(row.at(3)),
            },
            row.at(KEY_FIELDS));
    }
    return ledger;
}

std::size_t count_differing_entries(const OrderedCounter<PieceKey>& expected, const OrderedCounter<PieceKey>& actual) {
    const auto& expected_entries = expected.entries();
    const auto& actual_entries = actual.entries();
    const std::size_t shared = std::min(expected_entries.size(), actual_entries.size());
    std::size_t differing = std::max(expected_entries.size(), actual_entries.size()) - shared;
    for (std::size_t index = 0; index < shared; ++index) {
        differing += expected_entries.at(index) == actual_entries.at(index) ? 0U : 1U;
    }
    return differing;
}

OrderedCounter<LKey> read_l_ledger(const Fixture& fixture, const nlohmann::json& entry) {
    OrderedCounter<LKey> ledger;
    for (const std::array<std::int64_t, L_KEY_FIELDS + 1>& row :
         fixture.read_rows<std::int64_t, L_KEY_FIELDS + 1>(entry)) {
        ledger.add({.height_plates = static_cast<int>(row.at(0)), .colour_id = static_cast<int>(row.at(1))},
                   row.at(L_KEY_FIELDS));
    }
    return ledger;
}

std::size_t count_differing_l_entries(const OrderedCounter<LKey>& expected, const OrderedCounter<LKey>& actual) {
    return count_out_of_order(expected.entries(), actual.entries());
}

GoldenPlacement read_golden_placement(std::string_view case_name) {
    Fixture stage = read_golden_stage(case_name, PLACEMENT_STAGE);
    const nlohmann::json& cells = stage.inputs().at("cells");
    packing::PackingCells packing_cells{
        .grid = stage.read_grid<std::uint8_t>(cells.at("grid")),
        .colours = stage.read_grid<std::uint8_t>(cells.at("colours")),
        .visible = stage.read_grid<std::uint8_t>(cells.at("visible")),
        .fill = stage.read_grid<std::uint8_t>(cells.at("fill")),
        .base_layers = cells.at("base_layers").get<int>(),
    };
    BuildOptions options = read_build_options(stage.inputs().at("options"));
    return {.cells = std::move(packing_cells), .options = std::move(options), .stage = std::move(stage)};
}

Stock load_public_stock(std::string_view file_name) {
    return load_stock_file(std::filesystem::path(TEST_DATA_DIR) / file_name).stock;
}

}  // namespace itb::parity
