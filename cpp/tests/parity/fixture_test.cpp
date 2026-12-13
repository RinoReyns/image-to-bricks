#include "parity/fixture.hpp"

#include <gtest/gtest.h>

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <ios>
#include <numeric>
#include <string>
#include <string_view>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"

namespace {

using itb::GridShape;
using itb::parity::Fixture;

/// A new folder in the temporary folder, named after the running test.
std::filesystem::path make_case_dir() {
    const char* test_name = testing::UnitTest::GetInstance()->current_test_info()->name();
    const auto case_dir = std::filesystem::path(testing::TempDir()) / std::format("itb_fixture_{}", test_name);
    std::filesystem::remove_all(case_dir);
    std::filesystem::create_directories(case_dir);
    return case_dir;
}

void write_file(const std::filesystem::path& file_path, std::string_view content) {
    std::ofstream(file_path, std::ios::binary) << content;
}

template <typename T>
std::string to_bytes(const std::vector<T>& values) {
    std::string bytes;
    for (const T value : values) {
        const auto value_bytes = std::bit_cast<std::array<char, sizeof(T)>>(value);
        bytes.append(value_bytes.begin(), value_bytes.end());
    }
    return bytes;
}

/// What a synthetic stage holds: the JSON text of its output and the content of array.bin next to it.
struct Stage {
    std::string output;
    std::string array_bytes;
};

Fixture write_stage(const Stage& stage) {
    const std::filesystem::path case_dir = make_case_dir();
    write_file(case_dir / "array.bin", stage.array_bytes);
    write_file(case_dir / "stage.json",
               std::format(R"({{"inputs":{{}},"inputs_after":{{}},"output":{}}})", stage.output));
    return Fixture(case_dir / "stage.json");
}

std::string make_entry(std::string_view dtype, std::string_view shape) {
    return std::format(R"({{"array":"array.bin","dtype":"{}","shape":{}}})", dtype, shape);
}

template <typename Action>
std::string error_of(const Action& action) {
    try {
        action();
    } catch (const itb::Error& error) {
        return error.what();
    }
    return "no error";
}

void expect_error(const std::string& message, std::string_view problem) {
    EXPECT_NE(message.find(problem), std::string::npos) << message;
}

/// The error of reading the output of a stage as a grid of bytes.
std::string grid_error(const Stage& stage) {
    const Fixture fixture = write_stage(stage);
    return error_of([&] { static_cast<void>(fixture.read_grid<std::uint8_t>(fixture.output())); });
}

TEST(ParityFixture, AGridIsReadInLayerRowColumnOrder) {
    std::vector<std::uint8_t> cells(24);
    std::iota(cells.begin(), cells.end(), std::uint8_t{0});
    const Fixture fixture = write_stage({.output = make_entry("uint8", "[2,3,4]"), .array_bytes = to_bytes(cells)});
    const auto grid = fixture.read_grid<std::uint8_t>(fixture.output());
    EXPECT_EQ(grid.shape(), (GridShape{.layers = 2, .rows = 3, .columns = 4}));
    EXPECT_EQ(grid.at({.z = 1, .y = 0, .x = 2}), 14);
    EXPECT_EQ(grid.at({.z = 1, .y = 2, .x = 3}), 23);
}

TEST(ParityFixture, IntegerRowsKeepEveryBit) {
    const std::vector<std::int64_t> values{0, -1, 1234567890123, 7};
    const Fixture fixture = write_stage({.output = make_entry("int64", "[2,2]"), .array_bytes = to_bytes(values)});
    const auto rows = fixture.read_rows<std::int64_t, 2>(fixture.output());
    EXPECT_EQ(rows, (std::vector<std::array<std::int64_t, 2>>{{0, -1}, {1234567890123, 7}}));
}

TEST(ParityFixture, Int32VectorsKeepEveryBit) {
    const std::vector<std::int32_t> values{0, -1, 2147483647, 7};
    const Fixture fixture = write_stage({.output = make_entry("int32", "[4]"), .array_bytes = to_bytes(values)});
    EXPECT_EQ(fixture.read_vector<std::int32_t>(fixture.output()), values);
}

TEST(ParityFixture, FloatVectorsKeepEveryBit) {
    const std::vector<double> values{0.1, -2.6666666666666665, 1e-300};
    const Fixture fixture = write_stage({.output = make_entry("float64", "[3]"), .array_bytes = to_bytes(values)});
    EXPECT_EQ(fixture.read_vector<double>(fixture.output()), values);
}

TEST(ParityFixture, Float32VectorsKeepEveryBit) {
    const std::vector<float> values{0.1F, -2.6666667F, 1e-40F};
    const Fixture fixture = write_stage({.output = make_entry("float32", "[3]"), .array_bytes = to_bytes(values)});
    EXPECT_EQ(fixture.read_vector<float>(fixture.output()), values);
}

TEST(ParityFixture, ABooleanArrayIsReadAsZeroAndOne) {
    const Fixture fixture =
        write_stage({.output = make_entry("bool", "[3]"), .array_bytes = to_bytes(std::vector<std::uint8_t>{1, 0, 1})});
    EXPECT_EQ(fixture.read_vector<std::uint8_t>(fixture.output()), (std::vector<std::uint8_t>{1, 0, 1}));
}

TEST(ParityFixture, AnEmptyArrayKeepsItsShape) {
    const Fixture fixture = write_stage({.output = make_entry("float64", "[0,3]"), .array_bytes = ""});
    const auto array = fixture.read_array<double>(fixture.output());
    EXPECT_EQ(array.shape, (std::vector<std::size_t>{0, 3}));
    EXPECT_TRUE(array.values.empty());
}

TEST(ParityFixture, OptionsAndScalarsAreReadFromTheJson) {
    const std::filesystem::path case_dir = make_case_dir();
    write_file(case_dir / "stage.json",
               R"({"inputs":{"base":{"plates":2,"box":null,"zones":[1,3]}},"inputs_after":{"count":4},"output":2.5})");
    const Fixture fixture(case_dir / "stage.json");
    const auto& base = fixture.inputs().at("base");
    EXPECT_EQ(base.at("plates").get<int>(), 2);
    EXPECT_TRUE(base.at("box").is_null());
    EXPECT_EQ(base.at("zones").get<std::vector<int>>(), (std::vector<int>{1, 3}));
    EXPECT_EQ(fixture.inputs_after().at("count").get<int>(), 4);
    EXPECT_EQ(fixture.output().get<double>(), 2.5);
}

TEST(ParityFixture, AMissingStageFileIsNamedInTheError) {
    const std::string message = error_of([] { static_cast<void>(Fixture("itb_no_such_stage.json")); });
    EXPECT_EQ(message, "itb_no_such_stage.json: the file cannot be opened");
}

TEST(ParityFixture, AStageFileThatIsNotJsonIsRejected) {
    const std::filesystem::path case_dir = make_case_dir();
    write_file(case_dir / "stage.json", "not json");
    expect_error(error_of([&] { static_cast<void>(Fixture(case_dir / "stage.json")); }), "parse error");
}

TEST(ParityFixture, AStageFileWithoutAnOutputIsRejected) {
    const std::filesystem::path case_dir = make_case_dir();
    write_file(case_dir / "stage.json", R"({"inputs":{},"inputs_after":{}})");
    expect_error(error_of([&] { static_cast<void>(Fixture(case_dir / "stage.json")); }), "'output' not found");
}

TEST(ParityFixture, AValueThatNamesNoArrayIsRejected) {
    expect_error(grid_error({.output = R"({"array":"array.bin","dtype":"uint8"})", .array_bytes = ""}),
                 "not an array entry");
}

TEST(ParityFixture, AMissingArrayFileIsRejected) {
    expect_error(grid_error({.output = R"({"array":"gone.bin","dtype":"uint8","shape":[1,1,1]})", .array_bytes = ""}),
                 "gone.bin: the file cannot be opened");
}

TEST(ParityFixture, AnArrayOfAnotherTypeIsRejected) {
    expect_error(grid_error({.output = make_entry("int64", "[1,1,1]"), .array_bytes = "12345678"}),
                 "dtype int64 cannot be read as uint8");
}

TEST(ParityFixture, AFileThatDoesNotFitItsShapeIsRejected) {
    expect_error(grid_error({.output = make_entry("uint8", "[1,1,3]"), .array_bytes = "ab"}), "2 bytes do not fit");
}

TEST(ParityFixture, AShapeTooLargeToCountIsRejected) {
    expect_error(grid_error({.output = make_entry("uint8", "[4294967296,4294967296,2]"), .array_bytes = ""}),
                 "0 bytes do not fit");
}

TEST(ParityFixture, ABooleanOtherThanZeroAndOneIsRejected) {
    expect_error(grid_error({.output = make_entry("bool", "[1,1,1]"), .array_bytes = "\2"}), "other than 0 and 1");
}

TEST(ParityFixture, AnArrayWithTheWrongNumberOfDimensionsIsRejected) {
    expect_error(grid_error({.output = make_entry("uint8", "[1,1]"), .array_bytes = "a"}),
                 "an array of 2 dimensions was read as one of 3");
}

TEST(ParityFixture, RowsOfAnotherWidthAreRejected) {
    const Fixture fixture = write_stage({.output = make_entry("uint8", "[1,4]"), .array_bytes = "abcd"});
    const std::string message =
        error_of([&] { static_cast<void>(fixture.read_rows<std::uint8_t, 3>(fixture.output())); });
    expect_error(message, "rows of 4 values were read as rows of 3");
}

}  // namespace
