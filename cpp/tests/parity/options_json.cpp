#include "parity/options_json.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "itb/core/consts.hpp"
#include "itb/core/error.hpp"
#include "itb/core/options.hpp"

namespace itb::parity {
namespace {

using Json = nlohmann::json;

constexpr std::size_t SLICE_PART_COUNT = 3;  // [start, stop, step]
constexpr std::size_t SLICE_STEP_INDEX = 2;
constexpr std::size_t PAIR_PART_COUNT = 2;  // [key, value] and [long side, short side]
constexpr std::size_t COLOUR_CHANNEL_COUNT = 3;
constexpr int MAX_CHANNEL_VALUE = 255;

[[noreturn]] void reject(std::string_view expected, const Json& found) {
    throw Error(std::format("options JSON: expected {}, found {}", expected, found.dump()));
}

/// The fields of an options struct, written once for both directions: `visit` calls `visitor(key, member)` for
/// each of them. Specialised below for every struct that is a JSON object.
template <typename T>
struct Fields;

template <typename T>
concept HasFields = requires { Fields<T>::IS_OBJECT; };

template <typename T>
struct IsOptional : std::false_type {};

template <typename T>
struct IsOptional<std::optional<T>> : std::true_type {};

Json write_value(const CellRange& range);
Json write_value(const Box& box);
Json write_value(const Rgb& colour);
Json write_value(const PlateSize& size);
Json write_value(const std::vector<ColourAlias>& aliases);
template <typename T>
Json write_value(const T& value);

void read_value(const Json& json, int& value);
void read_value(const Json& json, double& value);
void read_value(const Json& json, bool& value);
void read_value(const Json& json, std::string& value);
void read_value(const Json& json, CellRange& range);
void read_value(const Json& json, Box& box);
void read_value(const Json& json, Rgb& colour);
void read_value(const Json& json, PlateSize& size);
void read_value(const Json& json, std::vector<ColourAlias>& aliases);
template <typename T>
void read_value(const Json& json, T& value);

template <>
struct Fields<FrontOval> {
    static constexpr bool IS_OBJECT = true;
    template <typename Visitor, typename Self>
    static void visit(const Visitor& visitor, Self& self) {
        visitor("z0", self.z0);
        visitor("z1", self.z1);
        visitor("h0", self.h0);
        visitor("h1", self.h1);
        visitor("colour_ids", self.colour_ids);
    }
};

template <>
struct Fields<AccentOption> {
    static constexpr bool IS_OBJECT = true;
    template <typename Visitor, typename Self>
    static void visit(const Visitor& visitor, Self& self) {
        visitor("box", self.box);
        visitor("colour_id", self.colour_id);
        visitor("width_studs", self.width_studs);
        visitor("depth_studs", self.depth_studs);
        visitor("note", self.note);
        visitor("only_colour_id", self.only_colour_id);
    }
};

template <>
struct Fields<Paint> {
    static constexpr bool IS_OBJECT = true;
    template <typename Visitor, typename Self>
    static void visit(const Visitor& visitor, Self& self) {
        visitor("box", self.box);
        visitor("colour_id", self.colour_id);
        visitor("is_deep", self.is_deep);
    }
};

template <>
struct Fields<BaseZone> {
    static constexpr bool IS_OBJECT = true;
    template <typename Visitor, typename Self>
    static void visit(const Visitor& visitor, Self& self) {
        visitor("colour_id", self.colour_id);
        visitor("kind", self.kind);
        visitor("side", self.side);
        visitor("size", self.size);
    }
};

template <>
struct Fields<LayoutPiece> {
    static constexpr bool IS_OBJECT = true;
    template <typename Visitor, typename Self>
    static void visit(const Visitor& visitor, Self& self) {
        visitor("layer", self.layer);
        visitor("x", self.x);
        visitor("y", self.y);
        visitor("width", self.width);
        visitor("depth", self.depth);
        visitor("colour", self.colour);
        visitor("shape", self.shape);
    }
};

template <>
struct Fields<LayeredBaseOptions> {
    static constexpr bool IS_OBJECT = true;
    template <typename Visitor, typename Self>
    static void visit(const Visitor& visitor, Self& self) {
        visitor("hidden_layers", self.hidden_layers);
        visitor("sparse_layers", self.sparse_layers);
        visitor("tie_every", self.tie_every);
        visitor("max_plate", self.max_plate);
        visitor("buy_sizes", self.buy_sizes);
        visitor("min_bridged", self.min_bridged);
    }
};

template <>
struct Fields<VoxelOptions> {
    static constexpr bool IS_OBJECT = true;
    template <typename Visitor, typename Self>
    static void visit(const Visitor& visitor, Self& self) {
        visitor("supersample", self.supersample);
        visitor("threshold", self.threshold);
        visitor("thin_threshold", self.thin_threshold);
        visitor("box", self.box);
        visitor("box_threshold", self.box_threshold);
    }
};

template <>
struct Fields<ColourOptions> {
    static constexpr bool IS_OBJECT = true;
    template <typename Visitor, typename Self>
    static void visit(const Visitor& visitor, Self& self) {
        visitor("allowed_colour_ids", self.allowed_colour_ids);
        visitor("colour_alias", self.colour_alias);
        visitor("max_colours", self.max_colours);
        visitor("colour_groups", self.colour_groups);
        visitor("smooth_iterations", self.smooth_iterations);
        visitor("absorb_min_region", self.absorb_min_region);
        visitor("missing_rgb", self.missing_rgb);
        visitor("trim_colour_ids", self.trim_colour_ids);
        visitor("trim_min_fraction", self.trim_min_fraction);
        visitor("trim_snap_layers", self.trim_snap_layers);
        visitor("trim_snap_min_area_ratio", self.trim_snap_min_area_ratio);
        visitor("despeckle_max_cells", self.despeckle_max_cells);
        visitor("neutral_enclaves", self.neutral_enclaves);
        visitor("dark_enclave_max_cells", self.dark_enclave_max_cells);
        visitor("front_ovals", self.front_ovals);
        visitor("paints", self.paints);
        visitor("accents", self.accents);
        visitor("carve_gap", self.carve_gap);
        visitor("carve_colour_id", self.carve_colour_id);
        visitor("carve_from_height", self.carve_from_height);
        visitor("carve_to_height", self.carve_to_height);
    }
};

template <>
struct Fields<ShapeOptions> {
    static constexpr bool IS_OBJECT = true;
    template <typename Visitor, typename Self>
    static void visit(const Visitor& visitor, Self& self) {
        visitor("front", self.front);
        visitor("shell_thickness_studs", self.shell_thickness_studs);
        visitor("thicken_thin", self.thicken_thin);
        visitor("thicken_box", self.thicken_box);
        visitor("thicken_sheet_boxes", self.thicken_sheet_boxes);
        visitor("sheet_direction", self.sheet_direction);
        visitor("prop_box", self.prop_box);
        visitor("prop_size_studs", self.prop_size_studs);
        visitor("prop_colour_id", self.prop_colour_id);
        visitor("drop_boxes", self.drop_boxes);
        visitor("fill_pinholes_max_cells", self.fill_pinholes_max_cells);
        visitor("open_gaps", self.open_gaps);
        visitor("join_corners_max_cells", self.join_corners_max_cells);
        visitor("ground_overhangs_max_plates", self.ground_overhangs_max_plates);
        visitor("ground_min_column_plates", self.ground_min_column_plates);
    }
};

template <>
struct Fields<PackingOptions> {
    static constexpr bool IS_OBJECT = true;
    template <typename Visitor, typename Self>
    static void visit(const Visitor& visitor, Self& self) {
        visitor("hidden_any_colour", self.hidden_any_colour);
        visitor("prefer_bricks", self.prefer_bricks);
        visitor("harmonize_bricks", self.harmonize_bricks);
        visitor("merge_plates", self.merge_plates);
        visitor("anchor_floating", self.anchor_floating);
    }
};

template <>
struct Fields<RepairOptions> {
    static constexpr bool IS_OBJECT = true;
    template <typename Visitor, typename Self>
    static void visit(const Visitor& visitor, Self& self) {
        visitor("tie_repair", self.tie_repair);
        visitor("tie_max_recoloured_cells", self.tie_max_recoloured_cells);
        visitor("tie_min_hanging_pieces", self.tie_min_hanging_pieces);
        visitor("tie_drop_max_pieces", self.tie_drop_max_pieces);
        visitor("retile", self.retile);
        visitor("retile_box", self.retile_box);
        visitor("retile_reach_studs", self.retile_reach_studs);
        visitor("retile_drop_max_pieces", self.retile_drop_max_pieces);
        visitor("cleanup_small", self.cleanup_small);
        visitor("cleanup_extra_stacks", self.cleanup_extra_stacks);
        visitor("cleanup_extra_seams", self.cleanup_extra_seams);
        visitor("use_l_pieces", self.use_l_pieces);
        visitor("l_skip_boxes", self.l_skip_boxes);
    }
};

template <>
struct Fields<BaseOptions> {
    static constexpr bool IS_OBJECT = true;
    template <typename Visitor, typename Self>
    static void visit(const Visitor& visitor, Self& self) {
        visitor("plates", self.plates);
        visitor("brick_bands", self.brick_bands);
        visitor("margin_studs", self.margin_studs);
        visitor("is_margin_auto", self.is_margin_auto);
        visitor("min_tip_angle_degrees", self.min_tip_angle_degrees);
        visitor("shape", self.shape);
        visitor("corner_radius_studs", self.corner_radius_studs);
        visitor("colour_id", self.colour_id);
        visitor("footprint_layers", self.footprint_layers);
        visitor("zones", self.zones);
        visitor("zone_seed", self.zone_seed);
        visitor("hidden_any_colour", self.hidden_any_colour);
        visitor("layered", self.layered);
        visitor("layout", self.layout);
        visitor("layout_path", self.layout_path);
        visitor("fill_colour_ids", self.fill_colour_ids);
    }
};

template <>
struct Fields<OutputOptions> {
    static constexpr bool IS_OBJECT = true;
    template <typename Visitor, typename Self>
    static void visit(const Visitor& visitor, Self& self) {
        visitor("write_views", self.write_views);
        visitor("debug", self.debug);
        visitor("make_pdf", self.make_pdf);
        visitor("show_layer_below", self.show_layer_below);
    }
};

template <>
struct Fields<BuildOptions> {
    static constexpr bool IS_OBJECT = true;
    template <typename Visitor, typename Self>
    static void visit(const Visitor& visitor, Self& self) {
        visitor("voxel", self.voxel);
        visitor("colour", self.colour);
        visitor("shape", self.shape);
        visitor("packing", self.packing);
        visitor("repair", self.repair);
        visitor("base", self.base);
        visitor("output", self.output);
    }
};

Json write_value(const CellRange& range) {
    Json slice = Json::object();
    slice.emplace("slice", Json::array({range.start, range.stop, nullptr}));
    return slice;
}

Json write_value(const Box& box) {
    return Json::array({write_value(box.z), write_value(box.y), write_value(box.x)});
}

Json write_value(const Rgb& colour) {
    return Json::array({colour.red, colour.green, colour.blue});
}

Json write_value(const PlateSize& size) {
    return Json::array({size.long_side, size.short_side});
}

Json write_value(const std::vector<ColourAlias>& aliases) {
    Json pairs = Json::array();
    for (const ColourAlias& alias : aliases) {
        pairs.push_back(Json::array({alias.matched_colour_id, alias.used_colour_id}));
    }
    Json dictionary = Json::object();
    dictionary.emplace("pairs", std::move(pairs));
    return dictionary;
}

template <typename T>
Json write_value(const T& value) {
    if constexpr (HasFields<T>) {
        Json object = Json::object();
        Fields<T>::visit([&object](const char* key, const auto& member) { object.emplace(key, write_value(member)); },
                         value);
        return object;
    } else if constexpr (IsOptional<T>::value) {
        return value.has_value() ? write_value(*value) : Json(nullptr);
    } else if constexpr (std::is_same_v<T, int> || std::is_same_v<T, double> || std::is_same_v<T, bool> ||
                         std::is_same_v<T, std::string>) {
        return Json(value);
    } else {
        Json list = Json::array();
        for (const auto& item : value) {
            list.push_back(write_value(item));
        }
        return list;
    }
}

void require_list(const Json& json, std::size_t size) {
    if (!json.is_array() || json.size() != size) {
        reject(std::format("a list of {} values", size), json);
    }
}

void read_value(const Json& json, int& value) {
    if (!json.is_number_integer() || !std::in_range<int>(json.get<std::int64_t>())) {
        reject("an integer that fits in 32 bits", json);
    }
    value = json.get<int>();
}

void read_value(const Json& json, double& value) {
    if (!json.is_number()) {
        reject("a number", json);
    }
    value = json.get<double>();
}

void read_value(const Json& json, bool& value) {
    if (!json.is_boolean()) {
        reject("true or false", json);
    }
    value = json.get<bool>();
}

void read_value(const Json& json, std::string& value) {
    if (!json.is_string()) {
        reject("a text", json);
    }
    value = json.get<std::string>();
}

void read_value(const Json& json, CellRange& range) {
    const Json& parts = json.at("slice");
    require_list(parts, SLICE_PART_COUNT);
    if (!parts.at(SLICE_STEP_INDEX).is_null()) {
        reject("a slice without a step", json);
    }
    read_value(parts.at(0), range.start);
    read_value(parts.at(1), range.stop);
}

void read_value(const Json& json, Box& box) {
    require_list(json, SLICE_PART_COUNT);
    read_value(json.at(0), box.z);
    read_value(json.at(1), box.y);
    read_value(json.at(2), box.x);
}

void read_value(const Json& json, Rgb& colour) {
    require_list(json, COLOUR_CHANNEL_COUNT);
    std::array<int, COLOUR_CHANNEL_COUNT> channels{};
    for (std::size_t index = 0; index < channels.size(); ++index) {
        read_value(json.at(index), channels.at(index));
    }
    if (std::ranges::any_of(channels, [](int channel) { return channel < 0 || channel > MAX_CHANNEL_VALUE; })) {
        reject("a colour with channels from 0 to 255", json);
    }
    colour = {
        .red = static_cast<std::uint8_t>(channels.at(0)),
        .green = static_cast<std::uint8_t>(channels.at(1)),
        .blue = static_cast<std::uint8_t>(channels.at(2)),
    };
}

void read_value(const Json& json, PlateSize& size) {
    require_list(json, PAIR_PART_COUNT);
    read_value(json.at(0), size.long_side);
    read_value(json.at(1), size.short_side);
}

void read_value(const Json& json, std::vector<ColourAlias>& aliases) {
    aliases.clear();
    for (const Json& pair : json.at("pairs")) {
        require_list(pair, PAIR_PART_COUNT);
        ColourAlias alias;
        read_value(pair.at(0), alias.matched_colour_id);
        read_value(pair.at(1), alias.used_colour_id);
        aliases.push_back(alias);
    }
}

template <typename T>
void read_value(const Json& json, T& value) {
    if constexpr (HasFields<T>) {
        Fields<T>::visit([&json](const char* key, auto& member) { read_value(json.at(key), member); }, value);
    } else if constexpr (IsOptional<T>::value) {
        typename T::value_type item{};
        if (json.is_null()) {
            value.reset();
        } else {
            read_value(json, item);
            value = std::move(item);
        }
    } else {
        value.clear();
        if (!json.is_array()) {
            reject("a list", json);
        }
        for (const Json& element : json) {
            typename T::value_type item{};
            read_value(element, item);
            value.push_back(std::move(item));
        }
    }
}

using JsonPair = std::pair<const Json*, const Json*>;

/// Counts the keys that only one of two objects has and queues the pairs of values of the keys they share.
std::size_t queue_object_members(const Json& expected, const Json& actual, std::vector<JsonPair>& queue) {
    std::size_t differing = 0;
    for (const auto& entry : expected.items()) {
        if (actual.contains(entry.key())) {
            queue.emplace_back(&entry.value(), &actual.at(entry.key()));
        } else {
            ++differing;
        }
    }
    for (const auto& entry : actual.items()) {
        differing += expected.contains(entry.key()) ? 0U : 1U;
    }
    return differing;
}

/// Counts the places that only one of two lists has and queues the pairs of items at the places they share.
std::size_t queue_list_items(const Json& expected, const Json& actual, std::vector<JsonPair>& queue) {
    const std::size_t common = std::min(expected.size(), actual.size());
    for (std::size_t index = 0; index < common; ++index) {
        queue.emplace_back(&expected.at(index), &actual.at(index));
    }
    return std::max(expected.size(), actual.size()) - common;
}

}  // namespace

Json write_build_options(const BuildOptions& options) {
    return write_value(options);
}

BuildOptions read_build_options(const Json& json) {
    BuildOptions options;
    read_value(json, options);
    return options;
}

Json write_layered_base_options(const LayeredBaseOptions& options) {
    return write_value(options);
}

LayeredBaseOptions read_layered_base_options(const Json& json) {
    LayeredBaseOptions options;
    read_value(json, options);
    return options;
}

Box read_box(const nlohmann::json& json) {
    Box box;
    read_value(json, box);
    return box;
}

std::vector<FrontOval> read_front_ovals(const Json& json) {
    std::vector<FrontOval> ovals;
    read_value(json, ovals);
    return ovals;
}

std::vector<Paint> read_paints(const Json& json) {
    std::vector<Paint> paints;
    read_value(json, paints);
    return paints;
}

ColourOptions read_colour_options(const Json& json) {
    ColourOptions options;
    read_value(json, options);
    return options;
}

ShapeOptions read_shape_options(const Json& json) {
    ShapeOptions options;
    read_value(json, options);
    return options;
}

VoxelOptions read_voxel_options(const Json& json) {
    VoxelOptions options;
    read_value(json, options);
    return options;
}

std::size_t count_differing_values(const Json& expected, const Json& actual) {
    std::size_t differing = 0;
    std::vector<JsonPair> unvisited;
    unvisited.emplace_back(&expected, &actual);
    while (!unvisited.empty()) {
        const auto [left, right] = unvisited.back();
        unvisited.pop_back();
        if (left->is_object() && right->is_object()) {
            differing += queue_object_members(*left, *right, unvisited);
        } else if (left->is_array() && right->is_array()) {
            differing += queue_list_items(*left, *right, unvisited);
        } else if (*left != *right) {
            ++differing;
        }
    }
    return differing;
}

}  // namespace itb::parity
