#ifndef ITB_TESTS_PARITY_OPTIONS_JSON_HPP
#define ITB_TESTS_PARITY_OPTIONS_JSON_HPP

/// @file
/// The options of the build as JSON values in the form the Python fixtures use (cpp/tools/parity/stage_encoding.py,
/// option_defaults.py): the keys are the Python field names, a box is a list of three {"slice": [start, stop, null]},
/// a colour or plate size a list of numbers, a dict {"pairs": [[key, value], ...]}, no value is null.

#include <cstddef>
#include <nlohmann/json_fwd.hpp>
#include <vector>

#include "itb/core/options.hpp"

namespace itb::parity {

/// All options as a JSON object with one key per group.
/// @param options the options.
/// @return the JSON form.
[[nodiscard]] nlohmann::json write_build_options(const BuildOptions& options);

/// Reads all options from the JSON form of a Python `BuildOptions`.
/// @param json an object with one key per group, as a stage fixture holds it in "options".
/// @return the options.
/// @throws itb::Error when a value has the wrong type or is out of range.
/// @throws nlohmann::json::exception when a key is missing.
[[nodiscard]] BuildOptions read_build_options(const nlohmann::json& json);

/// The layered base options as a JSON object.
/// @param options the options.
/// @return the JSON form.
[[nodiscard]] nlohmann::json write_layered_base_options(const LayeredBaseOptions& options);

/// Reads the layered base options from their JSON form.
/// @param json the object.
/// @return the options.
/// @throws itb::Error as read_build_options.
[[nodiscard]] LayeredBaseOptions read_layered_base_options(const nlohmann::json& json);

/// Reads the voxel options from the JSON form of a Python `VoxelOptions`.
/// @param json the object, as a stage fixture holds it in "voxel".
/// @return the options.
/// @throws itb::Error as read_build_options.
[[nodiscard]] VoxelOptions read_voxel_options(const nlohmann::json& json);

/// Reads the colour options from the JSON form of a Python `ColourOptions`.
/// @param json the object, as a stage fixture holds it in "colour".
/// @return the options.
/// @throws itb::Error as read_build_options.
[[nodiscard]] ColourOptions read_colour_options(const nlohmann::json& json);

/// Reads the shape options from the JSON form of a Python `ShapeOptions`.
/// @param json the object, as a stage fixture holds it in "shape".
/// @return the options.
/// @throws itb::Error as read_build_options.
[[nodiscard]] ShapeOptions read_shape_options(const nlohmann::json& json);

/// Reads a box from its JSON form, a list of three slices.
/// @param json the list, as a stage fixture holds it in "box".
/// @return the box.
/// @throws itb::Error as read_build_options.
[[nodiscard]] Box read_box(const nlohmann::json& json);

/// Reads --front-oval values from the JSON form of a list of Python `FrontOval`s.
/// @param json the list, as a stage fixture holds it in "ovals".
/// @return the ovals, in order.
/// @throws itb::Error as read_build_options.
[[nodiscard]] std::vector<FrontOval> read_front_ovals(const nlohmann::json& json);

/// Reads --paint / --paint-deep values from the JSON form of a list of Python `Paint`s.
/// @param json the list, as a stage fixture holds it in "paints".
/// @return the paints, in order.
/// @throws itb::Error as read_build_options.
[[nodiscard]] std::vector<Paint> read_paints(const nlohmann::json& json);

/// Counts the values in which two JSON values differ: every key that only one object has, every list place that only
/// one list has, and every pair of different numbers, strings, booleans or nulls. Numbers compare by value, so 15 and
/// 15.0 are equal.
/// @param expected the reference value.
/// @param actual the value under test.
/// @return 0 when both are the same.
[[nodiscard]] std::size_t count_differing_values(const nlohmann::json& expected, const nlohmann::json& actual);

}  // namespace itb::parity

#endif  // ITB_TESTS_PARITY_OPTIONS_JSON_HPP
