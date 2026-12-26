#ifndef ITB_TESTS_PARITY_PASS_INPUT_HPP
#define ITB_TESTS_PARITY_PASS_INPUT_HPP

/// @file
/// What the passes after tie repair start from in the packing fixtures: a repair case of the tie_repair pack gives
/// Python's pieces after that repair, its grid, the golden pack's visible cells, hang_min and stock ledger.

#include <optional>
#include <string_view>
#include <vector>

#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"
#include "itb/packing/repair_passes.hpp"

namespace itb::parity {

/// The input of the passes after a repair case.
struct RepairedInput {
    packing::PassContext context;     ///< grid, visible cells, base layers, hang_min; the stock pointer is left unset
    std::vector<PlacedBrick> bricks;  ///< Python's pieces after the repair
    std::optional<Stock> stock;       ///< the public stock with the ledger after the repair, if the case has one
    BuildOptions options;             ///< the golden build's settings
};

/// The input after a repair case of the tie_repair pack.
/// @param repair_case the case's name.
/// @return the input.
/// @throws itb::Error when a value cannot be read.
[[nodiscard]] RepairedInput read_repaired_input(std::string_view repair_case);

/// The base margin `optimize_brick_placement` used in a golden build.
/// @param options the build's settings.
/// @return the margin, 0 without a base.
[[nodiscard]] int base_margin(const BuildOptions& options);

}  // namespace itb::parity

#endif  // ITB_TESTS_PARITY_PASS_INPUT_HPP
