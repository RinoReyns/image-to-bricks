#ifndef ITB_TESTS_PARITY_FIXTURE_HPP
#define ITB_TESTS_PARITY_FIXTURE_HPP

/// @file
/// Reader of the stage fixtures that cpp/tools/parity records from the Python pipeline. A folder of parity_data holds
/// one pack: cases.json (a record per recorded call, named by case) and the arrays.<n>.bin files with the raw arrays
/// that the records name (docs/cpp_port/ARCHITECTURE.md, "Parity fixtures").

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <memory>
#include <nlohmann/json.hpp>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/core/grid.hpp"

namespace itb::parity {

static_assert(std::endian::native == std::endian::little, "the .bin files of the fixtures are little-endian");

/// The numpy dtypes that can be read as values of type T.
template <typename T>
struct FixtureDtypes;

/// A boolean array is read as 0 and 1.
template <>
struct FixtureDtypes<std::uint8_t> {
    static constexpr std::array<std::string_view, 2> NAMES{"uint8", "bool"};
};

template <>
struct FixtureDtypes<std::int32_t> {
    static constexpr std::array<std::string_view, 1> NAMES{"int32"};
};

template <>
struct FixtureDtypes<std::int64_t> {
    static constexpr std::array<std::string_view, 1> NAMES{"int64"};
};

template <>
struct FixtureDtypes<float> {
    static constexpr std::array<std::string_view, 1> NAMES{"float32"};
};

template <>
struct FixtureDtypes<double> {
    static constexpr std::array<std::string_view, 1> NAMES{"float64"};
};

/// A type that fixture arrays can be read as.
template <typename T>
concept FixtureElement = requires { FixtureDtypes<T>::NAMES; };

/// The cases and arrays of one folder (defined in fixture.cpp).
class FixturePack;

/// An array of any number of dimensions: its numpy shape and its values in C order.
template <FixtureElement T>
struct FixtureArray {
    std::vector<std::size_t> shape;
    std::vector<T> values;
};

/// One case of a pack. Scalars, lists and options are read from its JSON values; arrays through the read functions,
/// which take the JSON entry that names the array. Every problem is an itb::Error that starts with the path of the
/// pack and names the case. The pack of a folder is read once and kept for the rest of the run.
class Fixture {
public:
    /// The case case_name of the pack in folder, such as (parity_data/robot, "add_base"). Arrays are read on request.
    /// @throws itb::Error when the pack cannot be read or has no such case.
    Fixture(const std::filesystem::path& folder, std::string_view case_name);

    /// The names of the cases of the pack in folder, sorted.
    /// @throws itb::Error when the pack cannot be read.
    [[nodiscard]] static std::vector<std::string> case_names(const std::filesystem::path& folder);

    /// Every parameter of the recorded call, by name, as it was before the call.
    [[nodiscard]] const nlohmann::json& inputs() const;

    /// The parameters that the call changed in place, by name, as they were after it.
    [[nodiscard]] const nlohmann::json& inputs_after() const;

    /// What the call returned.
    [[nodiscard]] const nlohmann::json& output() const;

    /// The recorded function, such as "image_to_bricks.mesh.voxelize.surface_mask".
    [[nodiscard]] std::string function() const;

    /// The array that entry names, with any number of dimensions.
    template <FixtureElement T>
    [[nodiscard]] FixtureArray<T> read_array(const nlohmann::json& entry) const {
        const StoredArray stored = load_array(entry, FixtureDtypes<T>::NAMES, sizeof(T));
        std::vector<T> values(stored.bytes.size() / sizeof(T));
        if (!values.empty()) {
            std::memcpy(values.data(), stored.bytes.data(), stored.bytes.size());
        }
        return {.shape = stored.shape, .values = std::move(values)};
    }

    /// A one-dimensional array.
    template <FixtureElement T>
    [[nodiscard]] std::vector<T> read_vector(const nlohmann::json& entry) const {
        FixtureArray<T> array = read_array<T>(entry);
        require_dimensions(array.shape, 1);
        return std::move(array.values);
    }

    /// A three-dimensional array as a grid [z, y, x].
    template <FixtureElement T>
    [[nodiscard]] Grid3D<T> read_grid(const nlohmann::json& entry) const {
        FixtureArray<T> array = read_array<T>(entry);
        require_dimensions(array.shape, 3);
        const GridShape shape{.layers = array.shape.at(0), .rows = array.shape.at(1), .columns = array.shape.at(2)};
        return {shape, std::move(array.values)};
    }

    /// A two-dimensional array with Width columns, such as vertex positions (N, 3), as one std::array per row.
    template <FixtureElement T, std::size_t Width>
    [[nodiscard]] std::vector<std::array<T, Width>> read_rows(const nlohmann::json& entry) const {
        const FixtureArray<T> array = read_array<T>(entry);
        require_dimensions(array.shape, 2);
        require_row_width(array.shape.at(1), Width);
        std::vector<std::array<T, Width>> rows(array.shape.at(0));
        auto next_value = array.values.begin();
        for (std::array<T, Width>& row : rows) {
            for (T& value : row) {
                value = *next_value++;
            }
        }
        return rows;
    }

private:
    /// The content of one .bin file, checked against its JSON entry.
    struct StoredArray {
        std::vector<std::size_t> shape;
        std::vector<char> bytes;
    };

    [[nodiscard]] StoredArray load_array(const nlohmann::json& entry, std::span<const std::string_view> dtypes,
                                         std::size_t element_size) const;
    /// The start of every message of an error: the pack, the case.
    [[nodiscard]] std::string where() const;
    void require_dimensions(const std::vector<std::size_t>& shape, std::size_t expected_count) const;
    void require_row_width(std::size_t width, std::size_t expected_width) const;

    std::shared_ptr<const FixturePack> pack_;
    std::string case_name_;
    const nlohmann::json* record_;  // inside pack_, which lives as long as this fixture
};

}  // namespace itb::parity

#endif  // ITB_TESTS_PARITY_FIXTURE_HPP
