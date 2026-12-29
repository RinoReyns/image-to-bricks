#ifndef ITB_INSTRUCTIONS_OWNERSHIP_CSV_HPP
#define ITB_INSTRUCTIONS_OWNERSHIP_CSV_HPP

/// @file
/// `<name>_owned_layers.csv`: `write_ownership_csv` of `image_to_bricks/instructions/owned_layers.py`.

#include <functional>
#include <string>
#include <vector>

#include "itb/analysis/owned_layers.hpp"

namespace itb::instructions {

/// The owned-layers CSV: per layer its name, pieces, owned, to buy, whether it is complete and whether the build can go
/// on from the bottom up to it.
/// @param layers the records, bottom layer first, from `analysis::ownership_by_layer`.
/// @param layer_name the name of a layer by its plate layer (model z), as the PDF prints it.
/// @return the text of the file, every row ended by CR LF.
[[nodiscard]] std::string ownership_csv_text(const std::vector<analysis::LayerOwnership>& layers,
                                             const std::function<std::string(int)>& layer_name);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_OWNERSHIP_CSV_HPP
