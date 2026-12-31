#ifndef ITB_CORE_SCALE_BOXES_HPP
#define ITB_CORE_SCALE_BOXES_HPP

/// @file
/// `--boxes-for-studs` (`scale_boxes` of image_to_bricks/options.py): boxes written for one figure size, used on
/// another.

#include "itb/core/options.hpp"

namespace itb {

/// A box with every end multiplied by `factor`: the start is rounded down, the stop up, and the box stays at least one
/// cell wide. Ends beyond the range of an int are held at its limits.
/// @param box the box.
/// @param factor the scale (target studs / studs the box was written for).
/// @return the scaled box.
[[nodiscard]] Box scale_box(const Box& box, double factor);

/// The options with every voxel, thicken, sheet, retile, prop and accent box scaled by `factor`. The boxes of --paint,
/// --front-oval and --drop-box stay: they are in the real figure size.
/// @param options the options as the command line gave them.
/// @param factor the scale.
/// @return the options with the scaled boxes.
[[nodiscard]] BuildOptions scale_boxes(BuildOptions options, double factor);

}  // namespace itb

#endif  // ITB_CORE_SCALE_BOXES_HPP
