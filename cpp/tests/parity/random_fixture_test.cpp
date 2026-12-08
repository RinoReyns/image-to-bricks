// The random replicas of itb::numeric (numpy's legacy RandomState, CPython's random.Random) and Python's area ** 1.5,
// against the draws and values Python recorded (parity_data/random/<replica>.json, written by
// cpp/tools/parity/random_fixtures.py). Bit for bit: every draw is exact integer or power-of-two arithmetic.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "itb/numeric/power_three_halves.hpp"
#include "itb/numeric/random/legacy_random_state.hpp"
#include "itb/numeric/random/python_random.hpp"
#include "parity/fixture.hpp"
#include "parity/metric.hpp"

namespace {

using itb::parity::count_not_bit_identical;
using itb::parity::Fixture;
using Json = nlohmann::json;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view RANDOM_FOLDER = "random";
constexpr std::size_t FULL_DRAW_COUNT = 10'000;  // PLAN.md 4.2.1: the first 10 000 draws of each replica

Fixture read_random_fixture(std::string_view replica_name) {
    return Fixture(std::filesystem::path(PARITY_DATA_DIR) / RANDOM_FOLDER / (std::string(replica_name) + ".json"));
}

void print_draws_differing(std::string_view what, std::size_t differing) {
    itb::parity::print_metric_line({
        .phase = "P2 random",
        .case_name = "-",
        .what = what,
        .metric = "draws differing",
        .value = static_cast<double>(differing),
        .tolerance = 0.0,
    });
}

/// The uniform calls of one recorded stream, one after the other on one LegacyRandomState.
std::vector<double> draw_uniform_stream(const Json& stream) {
    itb::numeric::LegacyRandomState random_state(stream.at("seed").get<std::uint32_t>());
    std::vector<double> draws;
    for (const Json& call : stream.at("calls")) {
        const itb::numeric::UniformBounds bounds{.low = call.at("low").get<double>(),
                                                 .high = call.at("high").get<double>()};
        const std::vector<double> call_draws = random_state.uniform(bounds, call.at("draw_count").get<std::size_t>());
        draws.insert(draws.end(), call_draws.begin(), call_draws.end());
    }
    return draws;
}

TEST(RandomFixture, LegacyRandomStateDrawsWhatNumpyDrew) {
    const Fixture fixture = read_random_fixture("legacy_random_state");
    const Json& streams = fixture.inputs().at("streams");
    const Json& recorded = fixture.output().at("draws");
    ASSERT_EQ(streams.size(), recorded.size());
    std::size_t differing = 0;
    for (std::size_t index = 0; index < streams.size(); ++index) {
        differing += count_not_bit_identical(fixture.read_vector<double>(recorded.at(index)),
                                             draw_uniform_stream(streams.at(index)));
    }
    print_draws_differing("numpy RandomState(seed).uniform, 6 seeds (first 10 000 draws of seeds 1 and 2^32 - 1)",
                          differing);
    EXPECT_EQ(fixture.read_vector<double>(recorded.at(0)).size(), FULL_DRAW_COUNT);
    EXPECT_EQ(differing, 0U);
}

/// The weight lists of the python_random fixture, cut out of all_weights by their sizes.
std::vector<std::vector<double>> read_weight_lists(const Fixture& fixture) {
    const std::vector<double> all_weights = fixture.read_vector<double>(fixture.inputs().at("all_weights"));
    const std::vector<std::int64_t> sizes = fixture.read_vector<std::int64_t>(fixture.inputs().at("weight_list_sizes"));
    std::vector<std::vector<double>> weight_lists;
    weight_lists.reserve(sizes.size());
    std::size_t start = 0;
    for (const std::int64_t size : sizes) {
        const std::span<const double> weights =
            std::span<const double>(all_weights).subspan(start, static_cast<std::size_t>(size));
        weight_lists.emplace_back(weights.begin(), weights.end());
        start += static_cast<std::size_t>(size);
    }
    return weight_lists;
}

/// What one recorded stream draws: random() random_count times, then one choices call per weight list index.
struct PythonStreamDraws {
    std::vector<double> randoms;
    std::vector<std::int32_t> chosen;
};

/// abs(seed) of a recorded Python seed, which CPython seeds with (JSON holds 2^64 - 1 unsigned, -7 signed).
std::uint64_t read_seed_magnitude(const Json& seed) {
    if (seed.is_number_unsigned()) {
        return seed.get<std::uint64_t>();
    }
    const auto value = seed.get<std::int64_t>();
    return value < 0 ? 0U - static_cast<std::uint64_t>(value) : static_cast<std::uint64_t>(value);
}

PythonStreamDraws draw_python_stream(const Fixture& fixture, const Json& stream,
                                     const std::vector<std::vector<double>>& weight_lists) {
    itb::numeric::PythonRandom generator(read_seed_magnitude(stream.at("seed")));
    PythonStreamDraws draws;
    const auto random_count = stream.at("random_count").get<std::size_t>();
    draws.randoms.reserve(random_count);
    for (std::size_t draw_index = 0; draw_index < random_count; ++draw_index) {
        draws.randoms.push_back(generator.random());
    }
    const std::vector<std::int32_t> list_indices = fixture.read_vector<std::int32_t>(stream.at("weight_list_indices"));
    draws.chosen.reserve(list_indices.size());
    for (const std::int32_t list_index : list_indices) {
        const std::size_t chosen = generator.choices(weight_lists.at(static_cast<std::size_t>(list_index)));
        draws.chosen.push_back(static_cast<std::int32_t>(chosen));
    }
    return draws;
}

std::size_t count_differing_indices(const std::vector<std::int32_t>& expected,
                                    const std::vector<std::int32_t>& actual) {
    if (expected.size() != actual.size()) {
        return std::max(expected.size(), actual.size());
    }
    std::size_t differing = 0;
    for (std::size_t place = 0; place < expected.size(); ++place) {
        differing += expected.at(place) == actual.at(place) ? 0U : 1U;
    }
    return differing;
}

/// Draws differing over every recorded stream: random() draws, and chosen indices.
struct PythonRandomDifferences {
    std::size_t randoms = 0;
    std::size_t chosen = 0;
};

PythonRandomDifferences compare_python_streams(const Fixture& fixture) {
    const std::vector<std::vector<double>> weight_lists = read_weight_lists(fixture);
    const Json& streams = fixture.inputs().at("streams");
    PythonRandomDifferences differences;
    for (std::size_t index = 0; index < streams.size(); ++index) {
        const PythonStreamDraws draws = draw_python_stream(fixture, streams.at(index), weight_lists);
        differences.randoms += count_not_bit_identical(
            fixture.read_vector<double>(fixture.output().at("randoms").at(index)), draws.randoms);
        differences.chosen += count_differing_indices(
            fixture.read_vector<std::int32_t>(fixture.output().at("chosen").at(index)), draws.chosen);
    }
    return differences;
}

TEST(RandomFixture, PythonRandomDrawsAndChoosesWhatCPythonDid) {
    const Fixture fixture = read_random_fixture("python_random");
    const PythonRandomDifferences differences = compare_python_streams(fixture);
    print_draws_differing("CPython Random(seed).random, 7 seeds (first 10 000 draws of seeds 7 and 2^40 + 3)",
                          differences.randoms);
    print_draws_differing("CPython Random(seed).choices with weights area ** 1.5, after the random() draws",
                          differences.chosen);
    EXPECT_EQ(fixture.inputs().at("streams").at(0).at("random_count").get<std::size_t>(), FULL_DRAW_COUNT);
    EXPECT_EQ(differences.randoms, 0U);
    EXPECT_EQ(differences.chosen, 0U);
}

TEST(RandomFixture, PowerThreeHalvesIsPythonsAreaPower) {
    const Fixture fixture = read_random_fixture("power_three_halves");
    const std::vector<std::int64_t> values = fixture.read_vector<std::int64_t>(fixture.inputs().at("values"));
    std::vector<double> powers;
    powers.reserve(values.size());
    for (const std::int64_t value : values) {
        powers.push_back(itb::numeric::power_three_halves(value));
    }
    const std::size_t differing =
        count_not_bit_identical(fixture.read_vector<double>(fixture.output().at("powers")), powers);
    itb::parity::print_metric_line({
        .phase = "P2 random",
        .case_name = "-",
        .what = "area ** 1.5 for the areas 1 .. 30 of the joint re-tiling (Python: the platform's pow)",
        .metric = "values not bit-identical",
        .value = static_cast<double>(differing),
        .tolerance = 0.0,
    });
    EXPECT_FALSE(powers.empty());
    EXPECT_EQ(differing, 0U);
}

}  // namespace
