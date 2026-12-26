#include "parity/pass_input.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "itb/core/options.hpp"
#include "parity/fixture.hpp"
#include "parity/packing_checks.hpp"
#include "parity/piece_rows.hpp"

namespace itb::parity {
namespace {

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view TIE_REPAIR_FOLDER = "tie_repair";

}  // namespace

RepairedInput read_repaired_input(std::string_view repair_case) {
    const std::filesystem::path folder = std::filesystem::path(PARITY_DATA_DIR) / TIE_REPAIR_FOLDER;
    const Fixture repair(folder, repair_case);
    const nlohmann::json& repair_inputs = repair.inputs();
    GoldenPlacement golden = read_golden_placement(repair_inputs.at("golden_case").get<std::string>());
    RepairedInput input{
        .context =
            {
                .grid = repaired_grid(repair, golden.cells.grid),
                .visible = repair_inputs.value("figure_only", false) ? std::nullopt : golden.cells.visible,
                .base_layers = golden.cells.base_layers,
                .hang_min = repair_inputs.value("tie_min_hanging_pieces",
                                                static_cast<std::size_t>(golden.options.repair.tie_min_hanging_pieces)),
                .stock = nullptr,
            },
        .bricks = pieces_of(repair.read_rows<std::int32_t, 7>(repair.output().at("pieces"))),
        .stock = std::nullopt,
        .options = std::move(golden.options),
    };
    if (repair_inputs.contains("stock_file")) {
        input.stock = load_public_stock(repair_inputs.at("stock_file").get<std::string>());
        input.stock->used = read_ledger(repair, repair.inputs_after().at("used"));
    }
    return input;
}

int base_margin(const BuildOptions& options) {
    return options.base.plates > 0 ? options.base.margin_studs : 0;
}

}  // namespace itb::parity
