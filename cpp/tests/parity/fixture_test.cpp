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

constexpr std::string_view PACK_FORMAT = "itb-fixture-pack-1";

/// A new folder in the temporary folder, named after the running test (a pack is read once per folder and then kept,
/// so no two tests may write different packs into one folder).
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

/// The text of a cases.json with the given arrays (its "arrays" value) and cases (its "cases" value).
std::string pack_text(std::string_view arrays, std::string_view cases) {
    return std::format(R"({{"format":"{}","arrays":{},"cases":{}}})", PACK_FORMAT, arrays, cases);
}

/// What a synthetic pack holds: the JSON text of the output of its one case "stage" and the content of arrays.0.bin,
/// where the array "array" lies from the first byte to the last.
struct Stage {
    std::string output;
    std::string array_bytes;
};

std::filesystem::path write_pack(const Stage& stage) {
    const std::filesystem::path case_dir = make_case_dir();
    write_file(case_dir / "arrays.0.bin", stage.array_bytes);
    const std::string arrays =
        std::format(R"({{"array":{{"file":"arrays.0.bin","offset":0,"size":{}}}}})", stage.array_bytes.size());
    write_file(case_dir / "cases.json",
               pack_text(arrays, std::format(R"({{"stage":{{"inputs":{{}},"inputs_after":{{}},"output":{}}}}})",
                                             stage.output)));
    return case_dir;
}

Fixture write_stage(const Stage& stage) {
    return {write_pack(stage), "stage"};
}

/// The folder of a pack with the given text and no blob file.
std::filesystem::path write_pack_text(std::string_view text) {
    const std::filesystem::path case_dir = make_case_dir();
    write_file(case_dir / "cases.json", text);
    return case_dir;
}

std::string make_entry(std::string_view dtype, std::string_view shape) {
    return std::format(R"({{"array":"array","dtype":"{}","shape":{}}})", dtype, shape);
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
    const std::filesystem::path case_dir = write_pack_text(pack_text(
        "{}",
        R"({"stage":{"inputs":{"base":{"plates":2,"box":null,"zones":[1,3]}},"inputs_after":{"count":4},"output":2.5}})"));
    const Fixture fixture(case_dir, "stage");
    const auto& base = fixture.inputs().at("base");
    EXPECT_EQ(base.at("plates").get<int>(), 2);
    EXPECT_TRUE(base.at("box").is_null());
    EXPECT_EQ(base.at("zones").get<std::vector<int>>(), (std::vector<int>{1, 3}));
    EXPECT_EQ(fixture.inputs_after().at("count").get<int>(), 4);
    EXPECT_EQ(fixture.output().get<double>(), 2.5);
}

TEST(ParityFixture, AMissingPackIsNamedInTheError) {
    const std::string message = error_of([] { static_cast<void>(Fixture("itb_no_such_folder", "stage")); });
    expect_error(message, "itb_no_such_folder");
    expect_error(message, "cases.json: the file cannot be opened");
}

TEST(ParityFixture, APackThatIsNotJsonIsRejected) {
    const std::filesystem::path case_dir = write_pack_text("not json");
    expect_error(error_of([&] { static_cast<void>(Fixture(case_dir, "stage")); }), "parse error");
}

TEST(ParityFixture, APackOfAnotherFormatIsRejected) {
    const std::filesystem::path case_dir = write_pack_text(R"({"format":"other","arrays":{},"cases":{}})");
    expect_error(error_of([&] { static_cast<void>(Fixture(case_dir, "stage")); }), "the format is not");
}

TEST(ParityFixture, ACaseThatIsNotInThePackIsNamedInTheError) {
    const std::filesystem::path case_dir = write_pack({.output = "1", .array_bytes = ""});
    const std::string message = error_of([&] { static_cast<void>(Fixture(case_dir, "no_such_case")); });
    expect_error(message, "cases.json: there is no case no_such_case");
}

TEST(ParityFixture, ACaseWithoutAnOutputIsRejectedAndNamed) {
    const std::filesystem::path case_dir =
        write_pack_text(pack_text("{}", R"({"stage":{"inputs":{},"inputs_after":{}}})"));
    const std::string message = error_of([&] { static_cast<void>(Fixture(case_dir, "stage")); });
    expect_error(message, "cases.json: case stage: ");
    expect_error(message, "'output' not found");
}

TEST(ParityFixture, TheCasesOfAPackAreListedInOrder) {
    const std::filesystem::path case_dir = write_pack_text(pack_text(
        "{}", R"({"b":{"inputs":{},"inputs_after":{},"output":1},"a":{"inputs":{},"inputs_after":{},"output":2}})"));
    EXPECT_EQ(Fixture::case_names(case_dir), (std::vector<std::string>{"a", "b"}));
    EXPECT_EQ(Fixture(case_dir, "b").output().get<int>(), 1);
}

TEST(ParityFixture, ArraysThatShareOneBlobAreReadFromTheirOwnPlaces) {
    const std::filesystem::path case_dir = make_case_dir();
    write_file(case_dir / "arrays.0.bin", to_bytes(std::vector<std::int32_t>{1, 2, 0, 0, 3, 4, 5}));
    const std::string arrays =
        R"({"first":{"file":"arrays.0.bin","offset":0,"size":8},"second":{"file":"arrays.0.bin","offset":16,"size":12}})";
    const std::string entries =
        R"({"first":{"array":"first","dtype":"int32","shape":[2]},"second":{"array":"second","dtype":"int32","shape":[3]}})";
    write_file(
        case_dir / "cases.json",
        pack_text(arrays, std::format(R"({{"stage":{{"inputs":{{}},"inputs_after":{{}},"output":{}}}}})", entries)));
    const Fixture fixture(case_dir, "stage");
    EXPECT_EQ(fixture.read_vector<std::int32_t>(fixture.output().at("first")), (std::vector<std::int32_t>{1, 2}));
    EXPECT_EQ(fixture.read_vector<std::int32_t>(fixture.output().at("second")), (std::vector<std::int32_t>{3, 4, 5}));
}

TEST(ParityFixture, AValueThatNamesNoArrayIsRejected) {
    expect_error(grid_error({.output = R"({"array":"array","dtype":"uint8"})", .array_bytes = ""}),
                 "not an array entry");
}

TEST(ParityFixture, AnArrayThatIsNotInTheIndexIsRejectedWithItsCaseAndName) {
    const std::string message =
        grid_error({.output = R"({"array":"gone","dtype":"uint8","shape":[1,1,1]})", .array_bytes = ""});
    expect_error(message, "case stage: array gone: the array is not in the index");
}

TEST(ParityFixture, AnArrayPastTheEndOfItsBlobIsRejected) {
    const std::filesystem::path case_dir = make_case_dir();
    write_file(case_dir / "arrays.0.bin", "ab");
    write_file(
        case_dir / "cases.json",
        pack_text(
            R"({"array":{"file":"arrays.0.bin","offset":1,"size":4}})",
            R"({"stage":{"inputs":{},"inputs_after":{},"output":{"array":"array","dtype":"uint8","shape":[1,1,4]}}})"));
    const Fixture fixture(case_dir, "stage");
    expect_error(error_of([&] { static_cast<void>(fixture.read_grid<std::uint8_t>(fixture.output())); }),
                 "lies past the end of arrays.0.bin (2 bytes)");
}

TEST(ParityFixture, AMissingBlobFileIsRejected) {
    const std::filesystem::path case_dir = write_pack_text(pack_text(
        R"({"array":{"file":"arrays.7.bin","offset":0,"size":1}})",
        R"({"stage":{"inputs":{},"inputs_after":{},"output":{"array":"array","dtype":"uint8","shape":[1,1,1]}}})"));
    const Fixture fixture(case_dir, "stage");
    expect_error(error_of([&] { static_cast<void>(fixture.read_grid<std::uint8_t>(fixture.output())); }),
                 "arrays.7.bin: the file cannot be opened");
}

TEST(ParityFixture, AnArrayOfAnotherTypeIsRejected) {
    expect_error(grid_error({.output = make_entry("int64", "[1,1,1]"), .array_bytes = "12345678"}),
                 "case stage: array array: dtype int64 cannot be read as uint8");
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
