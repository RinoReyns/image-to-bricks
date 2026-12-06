#include "itb/core/model_json.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"

namespace itb {
namespace {

using Json = nlohmann::json;

constexpr int JSON_INDENT_SPACES = 1;
constexpr char EMPTY_CELL = '0';
constexpr char FILLED_CELL = '1';
constexpr std::size_t GRID_AXIS_COUNT = 3;
constexpr std::size_t ACCENT_VALUE_COUNT = 4;

/// A field of PlacedBrick and its key in the JSON object.
struct BrickField {
    const char* key;
    int PlacedBrick::* member;
};

constexpr auto BRICK_FIELDS = std::to_array<BrickField>({
    {.key = "x", .member = &PlacedBrick::x},
    {.key = "y", .member = &PlacedBrick::y},
    {.key = "z", .member = &PlacedBrick::z},
    {.key = "w", .member = &PlacedBrick::w},
    {.key = "d", .member = &PlacedBrick::d},
    {.key = "h_plates", .member = &PlacedBrick::h_plates},
    {.key = "color", .member = &PlacedBrick::colour},
    {.key = "notch", .member = &PlacedBrick::notch},
});

[[noreturn]] void reject(std::string_view problem) {
    throw Error(std::format("model JSON: {}", problem));
}

Json optional_to_json(const auto& value) {
    return value.has_value() ? Json(*value) : Json(nullptr);
}

std::string write_grid_row(const Grid3D<std::uint8_t>& grid, std::size_t z, std::size_t y) {
    std::string row;
    for (std::size_t x = 0; x < grid.shape().columns; ++x) {
        row.push_back(grid.at({.z = z, .y = y, .x = x}) == 0 ? EMPTY_CELL : FILLED_CELL);
    }
    return row;
}

Json write_grid(const Grid3D<std::uint8_t>& grid) {
    Json layers = Json::array();
    for (std::size_t z = 0; z < grid.shape().layers; ++z) {
        Json rows = Json::array();
        for (std::size_t y = 0; y < grid.shape().rows; ++y) {
            rows.push_back(write_grid_row(grid, z, y));
        }
        layers.push_back(std::move(rows));
    }
    return layers;
}

int read_int(const Json& object, const char* key) {
    const Json& value = object.at(key);
    if (!value.is_number_integer() || !std::in_range<int>(value.get<std::int64_t>())) {
        reject(std::format("'{}' must be an integer that fits in 32 bits", key));
    }
    return value.get<int>();
}

std::optional<int> read_optional_int(const Json& object, const char* key) {
    return object.at(key).is_null() ? std::nullopt : std::optional<int>(read_int(object, key));
}

std::optional<std::string> read_optional_string(const Json& object, const char* key) {
    return object.at(key).is_null() ? std::nullopt : std::optional<std::string>(object.at(key).get<std::string>());
}

void require_array(const Json& value, std::string_view name) {
    if (!value.is_array()) {
        reject(std::format("'{}' must be a list", name));
    }
}

void append_grid_row(const Json& row, std::size_t columns, std::vector<std::uint8_t>& values) {
    const auto& text = row.get_ref<const std::string&>();
    if (text.size() != columns || text.find_first_not_of("01") != std::string::npos) {
        reject(std::format("a grid row must be {} characters, each 0 or 1", columns));
    }
    for (const char cell : text) {
        values.push_back(cell == FILLED_CELL ? 1 : 0);
    }
}

GridShape read_grid_shape(const Json& model) {
    const Json& axes = model.at("grid_shape");
    require_array(axes, "grid_shape");
    if (axes.size() != GRID_AXIS_COUNT) {
        reject("'grid_shape' must have the layers, rows and columns");
    }
    return {
        .layers = axes.at(0).get<std::size_t>(),
        .rows = axes.at(1).get<std::size_t>(),
        .columns = axes.at(2).get<std::size_t>(),
    };
}

Grid3D<std::uint8_t> read_grid(const Json& model) {
    const GridShape shape = read_grid_shape(model);
    const Json& layers = model.at("grid");
    require_array(layers, "grid");
    std::vector<std::uint8_t> values;
    if (layers.size() != shape.layers) {
        reject(std::format("the grid has {} layers, its shape says {}", layers.size(), shape.layers));
    }
    for (const Json& layer : layers) {
        require_array(layer, "a grid layer");
        if (layer.size() != shape.rows) {
            reject(std::format("a grid layer must have {} rows", shape.rows));
        }
        for (const Json& row : layer) {
            append_grid_row(row, shape.columns, values);
        }
    }
    return {shape, std::move(values)};
}

void require_at_least(int value, int smallest, const char* key) {
    if (value < smallest) {
        reject(std::format("'{}' must be at least {}, not {}", key, smallest, value));
    }
}

Json write_model(const LegoModel& model) {
    const GridShape& shape = model.grid.shape();
    return {
        {"accents", model.accents},
        {"base_color", optional_to_json(model.base_colour)},
        {"base_layers", model.base_layers},
        {"base_margin", model.base_margin},
        {"bricks", model.bricks},
        {"format_version", MODEL_JSON_FORMAT_VERSION},
        {"front", optional_to_json(model.front)},
        {"grid", write_grid(model.grid)},
        {"grid_shape", {shape.layers, shape.rows, shape.columns}},
    };
}

LegoModel read_model(const Json& root) {
    if (read_int(root, "format_version") != MODEL_JSON_FORMAT_VERSION) {
        reject(std::format("format_version must be {}", MODEL_JSON_FORMAT_VERSION));
    }
    const int base_layers = read_int(root, "base_layers");
    const int base_margin = read_int(root, "base_margin");
    const std::optional<int> base_colour = read_optional_int(root, "base_color");
    return {
        .grid = read_grid(root),
        .bricks = root.at("bricks").get<std::vector<PlacedBrick>>(),
        .base_layers = base_layers,
        .base_colour = base_colour,
        .base_margin = base_margin,
        .accents = root.at("accents").get<std::vector<Accent>>(),
        .front = read_optional_string(root, "front"),
    };
}

}  // namespace

std::string model_to_json_text(const LegoModel& model) {
    try {
        return write_model(model).dump(JSON_INDENT_SPACES) + "\n";
    } catch (const Json::exception& error) {
        reject(error.what());
    }
}

LegoModel parse_model_json_text(std::string_view text) {
    try {
        return read_model(Json::parse(text));
    } catch (const Json::exception& error) {
        reject(error.what());
    }
}

void to_json(nlohmann::json& json, const PlacedBrick& brick) {
    json = Json::object();
    for (const BrickField& field : BRICK_FIELDS) {
        json.emplace(field.key, brick.*field.member);
    }
}

void from_json(const nlohmann::json& json, PlacedBrick& brick) {
    for (const BrickField& field : BRICK_FIELDS) {
        brick.*field.member = read_int(json, field.key);
    }
    require_at_least(brick.w, MIN_SIZE_STUDS, "w");
    require_at_least(brick.d, MIN_SIZE_STUDS, "d");
    require_at_least(brick.h_plates, MIN_SIZE_STUDS, "h_plates");
    require_at_least(brick.notch, NO_NOTCH, "notch");
    if (brick.notch > MAX_NOTCH) {
        reject(std::format("'notch' must be at most {}, not {}", MAX_NOTCH, brick.notch));
    }
}

void to_json(nlohmann::json& json, const Accent& accent) {
    json = Json::array({accent.z, accent.y, accent.x, accent.text});
}

void from_json(const nlohmann::json& json, Accent& accent) {
    if (!json.is_array() || json.size() != ACCENT_VALUE_COUNT) {
        reject("an accent must be the list [z, y, x, text]");
    }
    accent = {
        .z = json.at(0).get<int>(),
        .y = json.at(1).get<int>(),
        .x = json.at(2).get<int>(),
        .text = json.at(3).get<std::string>(),
    };
}

}  // namespace itb
