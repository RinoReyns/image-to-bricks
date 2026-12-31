// The console lines of the colour steps (itb/colours/colour_log.hpp); the expected texts are Python's
// (colour_sampling.py) for the same counts, the distances checked against numpy's median and percentile.

#include "itb/colours/colour_log.hpp"

#include <gtest/gtest.h>

#include <vector>

namespace {

TEST(ColourLog, CountLinesAreWordForWordPythons) {
    EXPECT_EQ(itb::colours::surface_voxels_line(945, 1755), "Surface voxels: 945 / 1755 filled");
    EXPECT_EQ(itb::colours::sampling_line(1484), "Sampling texture on 1484 exposed voxel faces...");
    EXPECT_EQ(itb::colours::missing_data_line(3, 945), "Missing-data grey voxels: 3 / 945 surface");
    EXPECT_EQ(itb::colours::trim_strays_cleared_line(2),
              "Trim snap: 2 trim cell(s) spread off the rings by smoothing / clean-up recoloured");
}

TEST(ColourLog, TheSampleDistanceLineHasNumpysMedianPercentileAndMaximum) {
    const std::vector<float> distances{1.0F, 2.5F, 4.0F, 0.5F, 3.3F};
    EXPECT_EQ(itb::colours::sample_distance_line(distances),
              "Surface sample distance to mesh (mm, stretched space): median=2.50, p95=3.86, max=4.00");
}

}  // namespace
