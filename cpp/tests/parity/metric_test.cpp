#include "parity/metric.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <vector>

#include "itb/core/error.hpp"

namespace {

using itb::parity::count_not_bit_identical;
using itb::parity::format_metric_line;
using itb::parity::ParityMetric;

TEST(ParityMetric, ALineHasTheTagAndSixFieldsSeparatedByBars) {
    const ParityMetric metric{
        .phase = "P2 options",
        .case_name = "robot",
        .what = "options of build_model",
        .metric = "values differing",
        .value = 0.0,
        .tolerance = 0.0,
    };
    EXPECT_EQ(format_metric_line(metric), "PARITY|P2 options|robot|options of build_model|values differing|0|0");
}

TEST(ParityMetric, ANumberIsWrittenAsItsShortestExactText) {
    const ParityMetric metric{
        .phase = "P3 mesh",
        .case_name = "-",
        .what = "vertices",
        .metric = "max abs error (mm)",
        .value = 2.5e-10,
        .tolerance = 1e-9,
    };
    EXPECT_EQ(format_metric_line(metric), "PARITY|P3 mesh|-|vertices|max abs error (mm)|2.5e-10|1e-09");
}

TEST(ParityMetric, AMetricWithoutToleranceIsForInformation) {
    const ParityMetric metric{
        .phase = "P8 speed",
        .case_name = "bear",
        .what = "C++ vs Python",
        .metric = "speed-up",
        .value = 6.0,
        .tolerance = std::nullopt,
    };
    EXPECT_EQ(format_metric_line(metric), "PARITY|P8 speed|bear|C++ vs Python|speed-up|6|info");
}

TEST(ParityMetric, ATextWithTheSeparatorOrALineEndIsRefused) {
    ParityMetric metric{
        .phase = "P2 options",
        .case_name = "-",
        .what = "a|b",
        .metric = "values differing",
        .value = 0.0,
        .tolerance = 0.0,
    };
    EXPECT_THROW(static_cast<void>(format_metric_line(metric)), itb::Error);
    metric.what = "a\nb";
    EXPECT_THROW(static_cast<void>(format_metric_line(metric)), itb::Error);
}

TEST(ParityMetric, NotBitIdenticalCountsPositionsWhoseBitsDiffer) {
    const std::vector<double> expected{1.0, 0.0, 2.0};
    EXPECT_EQ(count_not_bit_identical(expected, std::vector<double>{1.0, -0.0, 2.5}), 2U);
    EXPECT_EQ(count_not_bit_identical(expected, expected), 0U);
}

TEST(ParityMetric, NotBitIdenticalCountsTheLongerLengthWhenLengthsDiffer) {
    EXPECT_EQ(count_not_bit_identical(std::vector<double>{1.0}, std::vector<double>{1.0, 2.0, 3.0}), 3U);
}

}  // namespace
