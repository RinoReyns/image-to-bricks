#include "itb/instructions/ownership_csv.hpp"

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "itb/analysis/owned_layers.hpp"
#include "itb/instructions/csv_text.hpp"

namespace itb::instructions {
namespace {

/// "yes" or "no", as the file writes a flag.
/// @param flag the flag.
/// @return the word.
std::string_view yes_or_no(bool flag) {
    return flag ? "yes" : "no";
}

}  // namespace

std::string ownership_csv_text(const std::vector<analysis::LayerOwnership>& layers,
                               const std::function<std::string(int)>& layer_name) {
    const std::size_t buildable_layers = analysis::count_complete_layers_from_bottom(layers);
    CsvText csv;
    csv.add_row({"layer", "pieces", "owned", "to_buy", "complete", "buildable_from_bottom"});
    for (std::size_t index = 0; index < layers.size(); ++index) {
        const analysis::LayerOwnership& record = layers.at(index);
        csv.add_row({
            layer_name(record.layer),
            std::to_string(record.owned_pieces + record.pieces_to_buy),
            std::to_string(record.owned_pieces),
            std::to_string(record.pieces_to_buy),
            std::string(yes_or_no(analysis::is_complete(record))),
            std::string(yes_or_no(index < buildable_layers)),
        });
    }
    return csv.text();
}

}  // namespace itb::instructions
