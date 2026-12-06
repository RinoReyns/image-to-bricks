#ifndef ITB_CORE_MODEL_JSON_HPP
#define ITB_CORE_MODEL_JSON_HPP

/// @file
/// The model file of the C++ port: a LegoModel as JSON text that cpp/tools/parity/compare_builds.py loads into the
/// Python model. Keys, in alphabetical order: accents ([z, y, x, text] lists), base_color, base_layers, base_margin,
/// bricks (objects with the fields of PlacedBrick), format_version, front, grid (layers of rows of "0" and "1"
/// characters, [z][y][x]) and grid_shape ([layers, rows, columns]). The text is indented by one space and ends with a
/// newline, so that cpp/tools/parity/model_json.py writes the same bytes.

#include <nlohmann/json_fwd.hpp>
#include <string>
#include <string_view>

#include "itb/core/model.hpp"

namespace itb {

constexpr int MODEL_JSON_FORMAT_VERSION = 1;  ///< the "format_version" this code writes and reads

/// Writes a model as JSON text.
/// @param model the finished build.
/// @return the text of the model file.
/// @throws itb::Error when a text of the model is not valid UTF-8.
[[nodiscard]] std::string model_to_json_text(const LegoModel& model);

/// Reads the text of a model file.
/// @param text JSON as model_to_json_text writes it.
/// @return the model.
/// @throws itb::Error that starts with "model JSON:" when the text is not valid JSON, has another format version, lacks
/// a key, or holds a value that does not fit (a grid that disagrees with its shape, a piece with a size below 1).
[[nodiscard]] LegoModel parse_model_json_text(std::string_view text);

/// Writes a piece as a JSON object (nlohmann/json calls this for every PlacedBrick it converts).
/// @param json receives the object.
/// @param brick the piece.
void to_json(nlohmann::json& json, const PlacedBrick& brick);

/// Reads a piece from a JSON object with the fields of PlacedBrick (the key of the colour is "color").
/// @param json the object.
/// @param brick receives the piece.
/// @throws itb::Error when a field is not an integer in its allowed range.
/// @throws nlohmann::json::exception when a field is missing.
void from_json(const nlohmann::json& json, PlacedBrick& brick);

/// Writes an accent as the JSON list [z, y, x, text].
/// @param json receives the list.
/// @param accent the accent.
void to_json(nlohmann::json& json, const Accent& accent);

/// Reads an accent from the JSON list [z, y, x, text].
/// @param json the list.
/// @param accent receives the accent.
/// @throws itb::Error when the list does not have these four values.
void from_json(const nlohmann::json& json, Accent& accent);

}  // namespace itb

#endif  // ITB_CORE_MODEL_JSON_HPP
