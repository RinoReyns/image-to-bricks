#ifndef ITB_INSTRUCTIONS_SUBASSEMBLY_PAGES_HPP
#define ITB_INSTRUCTIONS_SUBASSEMBLY_PAGES_HPP

/// @file
/// The sub-assembly pages of the instruction PDF (`subassembly_pages.py`), placed right before the page of the step
/// a sub-assembly is placed on: one page per step for a big one (with the pages of its own sub-assemblies before the
/// step they are placed on, and its small inline parts as pre-steps "3a" on the step page or on pages of their own),
/// and one shared page for the small ones placed on the same step.

#include <optional>
#include <vector>

#include "itb/analysis/build_order.hpp"
#include "itb/core/model.hpp"
#include "itb/instructions/flowables.hpp"
#include "itb/instructions/instruction_notes.hpp"
#include "itb/instructions/layer_pages.hpp"

namespace itb::instructions {

/// Python's `PageInputs`: what the sub-assembly pages need.
struct SubassemblyPageInputs {
    const LegoModel* model = nullptr;                            ///< the model
    const PictureCatalogue* pictures = nullptr;                  ///< the pictures, sub-assembly maps and views included
    const std::optional<std::vector<bool>>* is_owned = nullptr;  ///< the Own and Buy flags, or none
    InlineLabels inline_labels;                                  ///< `inline_step_labels` of the build plan
};

/// Python's `pages_before_layer`: the pages of the sub-assemblies of `build` placed on `layer`: the shared page of the
/// small ones, then the pages of each big one, every page ended by a page break.
/// @param inputs the model, the pictures, the ownership and the inline labels
/// @param build the main model's build plan, or a sub-assembly's build
/// @param layer the step's layer
/// @param parent the sub-assembly whose build it is, or none for the main model
/// @return the blocks of the pages
/// @throws itb::Error when a picture is missing
[[nodiscard]] std::vector<Flowable> pages_before_layer(const SubassemblyPageInputs& inputs,
                                                       const analysis::Build& build, int layer,
                                                       const analysis::SubAssembly* parent);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_SUBASSEMBLY_PAGES_HPP
