/// @file
/// Parity of the palette matching (P4.2) against parity_data/palette_matching (palette_fixtures.py) and the golden
/// builds: OpenCV's k-means, CIEDE2000 (deviation D4: within a relative tolerance), the nearest palette colour,
/// enhance_colors, cluster_to_lego and map_regions_to_lego.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "itb/colours/mesh_colours.hpp"
#include "itb/colours/palette_lab.hpp"
#include "itb/colours/palette_matching.hpp"
#include "itb/core/grid.hpp"
#include "itb/numeric/colour/opencv_lab.hpp"
#include "itb/numeric/opencv_kmeans.hpp"
#include "itb/numeric/random/opencv_rng.hpp"
#include "parity/colour_grids.hpp"
#include "parity/fixture.hpp"
#include "parity/golden_cases.hpp"
#include "parity/metric.hpp"

namespace {

using itb::Grid3D;
using itb::colours::PaletteMatcher;
using itb::colours::SampledRgb;
using itb::numeric::KMeansPoint;
using itb::numeric::LabFloat;
using itb::parity::count_differing_cells;
using itb::parity::Fixture;
using itb::parity::GOLDEN_CASE_NAMES;
using itb::parity::read_colour_grid;
using Json = nlohmann::json;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view PALETTE_FOLDER = "palette_matching";
constexpr std::string_view PHASE = "P4 colours";
constexpr std::string_view MODULE = "image_to_bricks.colours.palette_matching.";
constexpr std::size_t MINIMUM_CASES = 40;

/// Deviation D4: the largest relative difference of a CIEDE2000 distance from numpy's.
constexpr double CIEDE2000_RELATIVE_TOLERANCE = 1e-4;

using CaseCheck = void (*)(std::string_view case_name, const Fixture& fixture);

const PaletteMatcher& matcher() {
    static const PaletteMatcher SHARED_MATCHER;
    return SHARED_MATCHER;
}

void report(std::string_view case_name, std::string_view what, std::string_view metric, double value,
            double tolerance) {
    itb::parity::print_metric_line({
        .phase = PHASE,
        .case_name = case_name,
        .what = what,
        .metric = metric,
        .value = value,
        .tolerance = tolerance,
    });
    EXPECT_LE(value, tolerance) << case_name << ": " << what;
}

void expect_none(std::string_view case_name, std::string_view what, std::string_view metric, std::size_t count) {
    report(case_name, what, metric, static_cast<double>(count), 0.0);
}

/// The palette ids of an optional list (None = empty: the whole palette).
std::vector<int> read_allowed(const Json& entry) {
    return entry.is_null() ? std::vector<int>{} : entry.get<std::vector<int>>();
}

void check_kmeans(std::string_view case_name, const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    const std::vector<KMeansPoint> points = fixture.read_rows<float, 3>(inputs.at("points"));
    itb::numeric::OpenCvRng rng(inputs.at("seed").get<std::uint64_t>());
    const itb::numeric::KMeansResult result =
        itb::numeric::opencv_kmeans(points,
                                    {
                                        .cluster_count = inputs.at("k").get<std::size_t>(),
                                        .max_iterations = inputs.at("iterations").get<int>(),
                                        .epsilon = inputs.at("epsilon").get<double>(),
                                        .attempts = inputs.at("attempts").get<int>(),
                                    },
                                    rng);
    const std::vector<std::int32_t> expected = fixture.read_vector<std::int32_t>(fixture.output().at(0));
    std::size_t differing = expected.size() == result.labels.size() ? 0U : expected.size() + 1;
    for (std::size_t index = 0; index < std::min(expected.size(), result.labels.size()); ++index) {
        differing += expected.at(index) == result.labels.at(index) ? 0U : 1U;
    }
    expect_none(case_name, "k-means labels", "labels differing", differing);
    const std::vector<double> compactness{fixture.output().at(1).get<double>()};
    expect_none(case_name, "k-means compactness", "values not bit-identical",
                itb::parity::count_not_bit_identical(compactness, std::vector<double>{result.compactness}));
}

std::vector<LabFloat> read_lab_rows(const Fixture& fixture, const Json& entry) {
    std::vector<LabFloat> rows;
    for (const std::array<float, 3>& row : fixture.read_rows<float, 3>(entry)) {
        rows.push_back({.lightness = row.at(0), .green_red = row.at(1), .blue_yellow = row.at(2)});
    }
    return rows;
}

void check_ciede2000(std::string_view case_name, const Fixture& fixture) {
    const std::vector<LabFloat> first = read_lab_rows(fixture, fixture.inputs().at("lab1"));
    const std::vector<LabFloat> second = read_lab_rows(fixture, fixture.inputs().at("lab2"));
    const std::vector<float> expected = fixture.read_array<float>(fixture.output()).values;
    ASSERT_EQ(expected.size(), first.size() * second.size()) << case_name;
    double largest_relative = 0.0;
    std::size_t not_bit_identical = 0;
    for (std::size_t row = 0; row < first.size(); ++row) {
        for (std::size_t column = 0; column < second.size(); ++column) {
            const float numpy_value = expected.at((row * second.size()) + column);
            const float value = itb::colours::ciede2000(first.at(row), second.at(column));
            not_bit_identical += value == numpy_value ? 0U : 1U;
            const double difference = std::abs(static_cast<double>(value) - static_cast<double>(numpy_value));
            largest_relative = std::max(largest_relative, difference / std::max(1.0, static_cast<double>(numpy_value)));
        }
    }
    report(case_name, "CIEDE2000 distances", "max error / max(1, distance)", largest_relative,
           CIEDE2000_RELATIVE_TOLERANCE);
    itb::parity::print_metric_line({
        .phase = PHASE,
        .case_name = case_name,
        .what = "CIEDE2000 distances",
        .metric = "values not bit-identical",
        .value = static_cast<double>(not_bit_identical),
        .tolerance = std::nullopt,
    });
}

void check_nearest(std::string_view case_name, const Fixture& fixture) {
    const std::vector<int> allowed = read_allowed(fixture.inputs().at("allowed"));
    const Json& rgb_entry = fixture.inputs().at("rgb");
    std::vector<itb::colours::RgbValues> colours;
    if (rgb_entry.at("dtype") == "uint8") {
        for (const std::array<std::uint8_t, 3>& rgb : fixture.read_rows<std::uint8_t, 3>(rgb_entry)) {
            colours.push_back(
                {static_cast<float>(rgb.at(0)), static_cast<float>(rgb.at(1)), static_cast<float>(rgb.at(2))});
        }
    } else {
        for (const std::array<double, 3>& rgb : fixture.read_rows<double, 3>(rgb_entry)) {
            colours.push_back(
                {static_cast<float>(rgb.at(0)), static_cast<float>(rgb.at(1)), static_cast<float>(rgb.at(2))});
        }
    }
    const std::vector<std::int32_t> expected = fixture.read_vector<std::int32_t>(fixture.output());
    ASSERT_EQ(expected.size(), colours.size()) << case_name;
    std::size_t differing = 0;
    for (std::size_t index = 0; index < colours.size(); ++index) {
        differing += matcher().nearest_colour_id(colours.at(index), allowed) == expected.at(index) ? 0U : 1U;
    }
    expect_none(case_name, "nearest palette colours", "ids differing", differing);
}

void check_enhance(std::string_view case_name, const Fixture& fixture) {
    const Grid3D<SampledRgb> enhanced =
        itb::colours::enhance_colours(read_colour_grid(fixture, fixture.inputs().at("colors")),
                                      fixture.read_grid<std::uint8_t>(fixture.inputs().at("mask")), matcher());
    expect_none(case_name, "enhanced colours", "cells differing",
                count_differing_cells(read_colour_grid(fixture, fixture.output()), enhanced));
}

void check_cluster(std::string_view case_name, const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    const itb::colours::ClusterSettings settings{
        .colour_groups = inputs.at("k").get<std::size_t>(),
        .allowed_colour_ids = read_allowed(inputs.at("allowed_ids")),
        .max_colours = inputs.at("max_colours").get<std::size_t>(),
    };
    const Grid3D<std::uint8_t> ids =
        itb::colours::cluster_to_lego(read_colour_grid(fixture, inputs.at("colors")),
                                      fixture.read_grid<std::uint8_t>(inputs.at("mask")), settings, matcher());
    expect_none(case_name, "palette ids of the k-means groups", "cells differing",
                count_differing_cells(fixture.read_grid<std::uint8_t>(fixture.output()), ids));
}

void check_regions(std::string_view case_name, const Fixture& fixture) {
    const Json& inputs = fixture.inputs();
    const itb::colours::RegionSettings settings{
        .colour_threshold = inputs.at("color_threshold").get<float>(),
        .min_region_size = inputs.at("min_region_size").get<std::size_t>(),
        .allowed_colour_ids = read_allowed(inputs.at("allowed")),
    };
    const Grid3D<std::uint8_t> ids =
        itb::colours::map_regions_to_lego(read_colour_grid(fixture, inputs.at("rgb_colors")),
                                          fixture.read_grid<std::uint8_t>(inputs.at("grid")), settings, matcher());
    expect_none(case_name, "palette ids of the regions", "cells differing",
                count_differing_cells(fixture.read_grid<std::uint8_t>(fixture.output()), ids));
}

std::map<std::string, CaseCheck> checks_by_function() {
    return {
        {"cv2.kmeans", &check_kmeans},
        {std::string(MODULE) + "ciede2000", &check_ciede2000},
        {std::string(MODULE) + "nearest_lego_color", &check_nearest},
        {std::string(MODULE) + "enhance_colors", &check_enhance},
        {std::string(MODULE) + "cluster_to_lego", &check_cluster},
        {std::string(MODULE) + "map_regions_to_lego", &check_regions},
    };
}

TEST(PaletteFixture, EveryCaseGivesPythonsResult) {
    const std::filesystem::path folder = std::filesystem::path(PARITY_DATA_DIR) / PALETTE_FOLDER;
    const std::map<std::string, CaseCheck> checks = checks_by_function();
    std::map<std::string, std::size_t> case_count_by_function;
    const std::vector<std::string> case_names = Fixture::case_names(folder);
    EXPECT_GE(case_names.size(), MINIMUM_CASES);
    for (const std::string& case_name : case_names) {
        const Fixture fixture(folder, case_name);
        const auto check = checks.find(fixture.function());
        if (check == checks.end()) {
            ADD_FAILURE() << case_name << ": no check for " << fixture.function();
            continue;
        }
        check->second(case_name, fixture);
        ++case_count_by_function.try_emplace(check->first, 0).first->second;
    }
    EXPECT_EQ(case_count_by_function.size(), checks.size()) << "every ported function has cases";
}

TEST(PaletteFixture, GoldenBuildsEnhanceAndGroupTheColoursAsPython) {
    for (const std::string_view case_name : GOLDEN_CASE_NAMES) {
        const std::filesystem::path folder = std::filesystem::path(PARITY_DATA_DIR) / case_name;
        check_enhance(case_name, Fixture(folder, "enhance_colors"));
        check_cluster(case_name, Fixture(folder, "cluster_to_lego"));
    }
}

}  // namespace
