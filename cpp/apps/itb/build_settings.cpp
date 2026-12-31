#include "itb/cli/build_settings.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "itb/base/base_ties.hpp"
#include "itb/base/layout_file.hpp"
#include "itb/cli/cli_errors.hpp"
#include "itb/cli/parsed_arguments.hpp"
#include "itb/cli/spec_parsing.hpp"
#include "itb/core/consts.hpp"
#include "itb/core/error.hpp"
#include "itb/core/number_text.hpp"
#include "itb/core/options.hpp"

namespace itb::cli {
namespace {

constexpr int BRICK_BAND_PLATES = 3;  // a band of base bricks is 3 plates high

/// The text of a required option (one that always has a default).
/// @param arguments the checked command line.
/// @param name the option.
/// @return the text.
std::string text_of(const ParsedArguments& arguments, const std::string& name) {
    return arguments.text(name).value_or("");
}

/// The boxes of a repeatable option as the options need them.
/// @param arguments the checked command line.
/// @param name the option.
/// @return the parsed boxes.
std::vector<Box> boxes_of(const ParsedArguments& arguments, const std::string& name) {
    std::vector<Box> boxes;
    for (const std::string& spec : arguments.texts(name)) {
        boxes.push_back(parse_box(spec, name));
    }
    return boxes;
}

/// The box of an option that takes none or one, with the message of the caller.
/// @param arguments the checked command line.
/// @param name the option.
/// @param example the example in the message ("10:24,16:26,16:26").
/// @return the box, or nothing.
std::optional<Box> box_or_nothing(const ParsedArguments& arguments, const std::string& name,
                                  const std::string& example) {
    const std::optional<std::string> text = arguments.text(name);
    if (!text.has_value() || text->empty()) {
        return std::nullopt;
    }
    return parse_box_or_say(*text, std::format("{} must look like {} (Z0:Z1,Y0:Y1,X0:X1)", name, example));
}

/// `_voxel_options` of cli.py.
VoxelOptions voxel_options(const ParsedArguments& arguments) {
    const int supersample = arguments.whole_number("--voxel-supersample");
    if (supersample > 1 && supersample % 2 == 0) {
        throw OptionError("--voxel-supersample must be odd (3, 5): cell edges then line up with the stud grid");
    }
    const std::optional<Box> box = box_or_nothing(arguments, "--voxel-box", "4:40,0:20,12:25");
    return {.supersample = std::max(1, supersample),
            .threshold = arguments.decimal_number("--voxel-threshold"),
            .thin_threshold = arguments.decimal_number("--voxel-thin-threshold"),
            .box = box,
            .box_threshold =
                box.has_value() ? std::optional(arguments.decimal_number("--voxel-box-threshold")) : std::nullopt};
}

/// The paints of --paint, then those of --paint-deep.
std::vector<Paint> paints_of(const ParsedArguments& arguments) {
    std::vector<Paint> paints;
    for (const std::string& spec : arguments.texts("--paint")) {
        paints.push_back(parse_paint("--paint", spec, false));
    }
    for (const std::string& spec : arguments.texts("--paint-deep")) {
        paints.push_back(parse_paint("--paint-deep", spec, true));
    }
    return paints;
}

/// `_colour_options` of cli.py.
ColourOptions colour_options(const ParsedArguments& arguments) {
    const ColourOptions defaults;
    ColourOptions colour;
    std::vector<int> allowed = colour_ids_of(arguments.text("--colors"));
    if (!allowed.empty()) {
        colour.allowed_colour_ids = std::move(allowed);
    }
    if (const auto alias = arguments.text("--color-alias"); alias.has_value() && !alias->empty()) {
        colour.colour_alias = parse_colour_aliases(*alias);
    }
    colour.max_colours = arguments.whole_number("--max-colors");
    colour.colour_groups = arguments.whole_number("--color-groups");
    colour.smooth_iterations = arguments.whole_number("--smooth-iters");
    colour.absorb_min_region = arguments.whole_number("--absorb-min-region");
    if (const auto missing = arguments.text("--missing-rgb"); missing.has_value() && !missing->empty()) {
        colour.missing_rgb = parse_rgb(*missing, "--missing-rgb");
    }
    colour.trim_colour_ids = colour_ids_of(arguments.text("--trim-colors"));
    colour.trim_min_fraction = arguments.decimal_number("--trim-min-fraction");
    colour.trim_snap_layers = arguments.whole_number("--trim-snap");
    colour.trim_snap_min_area_ratio = arguments.decimal_number("--trim-snap-similarity");
    colour.despeckle_max_cells = arguments.whole_number("--despeckle");
    colour.neutral_enclaves = arguments.flag("--neutral-enclaves");
    colour.dark_enclave_max_cells = arguments.whole_number("--dark-enclaves");
    for (const std::string& spec : arguments.texts("--front-oval")) {
        colour.front_ovals.push_back(parse_front_oval(spec));
    }
    colour.paints = paints_of(arguments);
    for (const std::string& spec : arguments.texts("--accent")) {
        colour.accents.push_back(parse_accent(spec));
    }
    if (const auto gap = arguments.number_pair("--carve-gap"); gap.has_value()) {
        colour.carve_gap = true;
        colour.carve_colour_id = colour_id_of(text_of(arguments, "--carve-color"));
        colour.carve_from_height = gap->first;
        colour.carve_to_height = gap->second;
    }
    static_cast<void>(defaults);
    return colour;
}

/// The side of --front as the model writes it.
std::optional<std::string> front_side(const ParsedArguments& arguments) {
    const std::optional<std::string> side = arguments.text("--front");
    if (!side.has_value()) {
        return std::nullopt;
    }
    return *side == "down" ? "-y" : (*side == "up" ? "+y" : (*side == "left" ? "-x" : "+x"));
}

/// `_shape_options` of cli.py.
ShapeOptions shape_options(const ParsedArguments& arguments) {
    ShapeOptions shape;
    const std::optional<Box> prop_box = box_or_nothing(arguments, "--prop-box", "8:20,18:27,18:27");
    const std::optional<Box> thicken_box = box_or_nothing(arguments, "--thicken-box", "10:24,16:26,16:26");
    shape.front = front_side(arguments);
    shape.shell_thickness_studs = arguments.whole_number("--shell");
    shape.thicken_thin = thicken_box.has_value();
    shape.thicken_box = thicken_box;
    for (const std::string& spec : arguments.texts("--thicken-sheet-box")) {
        shape.thicken_sheet_boxes.push_back(
            parse_box_or_say(spec, "--thicken-sheet-box must look like 70:82,0:20,0:20 (Z0:Z1,Y0:Y1,X0:X1)"));
    }
    shape.sheet_direction = text_of(arguments, "--sheet-dir") == "up" ? 1 : -1;
    shape.prop_box = prop_box;
    if (prop_box.has_value()) {
        shape.prop_size_studs = arguments.whole_number("--prop-size");
        if (const auto colour = arguments.text("--prop-color"); colour.has_value() && !colour->empty()) {
            shape.prop_colour_id = colour_id_of(*colour);
        }
    }
    shape.drop_boxes = boxes_of(arguments, "--drop-box");
    shape.fill_pinholes_max_cells = arguments.whole_number("--fill-pinholes");
    shape.open_gaps = arguments.flag("--open-gaps");
    shape.join_corners_max_cells = arguments.whole_number("--join-corners");
    shape.ground_overhangs_max_plates = arguments.whole_number("--ground-overhangs");
    shape.ground_min_column_plates = arguments.whole_number("--ground-min-column");
    return shape;
}

/// `_repair_options` of cli.py.
RepairOptions repair_options(const ParsedArguments& arguments) {
    RepairOptions repair;
    repair.tie_repair = !arguments.flag("--no-ties");
    repair.tie_max_recoloured_cells = std::max(0, arguments.whole_number("--tie-recolor"));
    repair.tie_min_hanging_pieces = std::max(1, arguments.whole_number("--tie-min-hang"));
    repair.tie_drop_max_pieces = std::max(0, arguments.whole_number("--tie-drop"));
    repair.retile = !arguments.flag("--no-retile");
    if (const auto text = arguments.text("--retile-box"); text.has_value() && !text->empty()) {
        repair.retile_box = parse_box(*text, "--retile-box");
    }
    repair.retile_reach_studs = std::max(1, arguments.whole_number("--retile-reach"));
    repair.retile_drop_max_pieces = std::max(0, arguments.whole_number("--retile-drop"));
    repair.cleanup_small = arguments.flag("--cleanup-small");
    repair.cleanup_extra_stacks = std::max(0, arguments.whole_number("--cleanup-stacks"));
    repair.cleanup_extra_seams = std::max(0, arguments.whole_number("--cleanup-seams"));
    repair.use_l_pieces = arguments.flag("--use-l-pieces");
    repair.l_skip_boxes = boxes_of(arguments, "--l-skip-box");
    return repair;
}

/// `_layered_base_options` of cli.py: the layered base packer, or nothing for the plate / brick packer.
/// @throws OptionError for options that cannot work together.
std::optional<LayeredBaseOptions> layered_base_options(const ParsedArguments& arguments) {
    const int hidden_layers = arguments.whole_number("--base-hidden-layers");
    const int sparse_layers = arguments.whole_number("--base-sparse-layers");
    const std::optional<PlateSize> max_plate = arguments.plate_size("--base-max-plate");
    if (hidden_layers <= 0) {
        if (max_plate.has_value() || sparse_layers != 0) {
            throw OptionError(
                "--base-max-plate / --base-sparse-layers need --base-hidden-layers (they only apply to the layered "
                "base)");
        }
        return std::nullopt;
    }
    if (sparse_layers < 0 || sparse_layers > hidden_layers) {
        throw OptionError(std::format("--base-sparse-layers must be 0..{} (only hidden layers can be sparse), got {}",
                                      hidden_layers, sparse_layers));
    }
    if (arguments.whole_number("--base-tie-every") < 1) {
        throw OptionError(
            std::format("--base-tie-every must be at least 1, got {}", arguments.whole_number("--base-tie-every")));
    }
    if (arguments.whole_number("--base") < hidden_layers + 1) {
        throw OptionError(
            std::format("--base-hidden-layers {} needs --base of at least {} (at least one visible layer on top)",
                        hidden_layers, hidden_layers + 1));
    }
    if (arguments.whole_number("--base-bricks") != 0) {
        throw OptionError(
            "--base-hidden-layers and --base-bricks cannot be combined (the layered base is plates only)");
    }
    LayeredBaseOptions layered;
    layered.hidden_layers = hidden_layers;
    layered.sparse_layers = sparse_layers;
    layered.tie_every = arguments.whole_number("--base-tie-every");
    layered.max_plate = max_plate.value_or(DEFAULT_BASE_MAX_PLATE);
    return layered;
}

/// The hand-built base of --base-layout, or none.
std::vector<LayoutPiece> layout_of(const ParsedArguments& arguments) {
    const std::string path = text_of(arguments, "--base-layout");
    if (path.empty()) {
        return {};
    }
    try {
        return base::load_layout(path, [](std::string_view name) { return colour_id_of(name); });
    } catch (const OptionError&) {
        throw;
    } catch (const Error& error) {
        throw OptionError(std::format("--base-layout: {}", error.what()));
    }
}

/// `_base_options` of cli.py.
BaseOptions base_options(const ParsedArguments& arguments) {
    const int plates = std::max(0, arguments.whole_number("--base"));
    const int brick_bands = std::max(0, arguments.whole_number("--base-bricks"));
    if (brick_bands > 0 && plates < BRICK_BAND_PLATES * brick_bands + 1) {
        throw OptionError(std::format(
            "--base-bricks {} needs --base of at least {} (bricks of 3 plates plus at least one plate on top to tie "
            "them "
            "together)",
            arguments.whole_number("--base-bricks"), BRICK_BAND_PLATES * arguments.whole_number("--base-bricks") + 1));
    }
    BaseOptions base;
    base.plates = plates;
    base.brick_bands = brick_bands;
    base.layered = layered_base_options(arguments);
    base.layout = layout_of(arguments);
    base.layout_path = text_of(arguments, "--base-layout");
    if (!text_of(arguments, "--base-fill-colors").empty() && !arguments.text("--stock").has_value()) {
        throw OptionError("--base-fill-colors needs --stock (it uses spare owned pieces)");
    }
    const std::string margin = text_of(arguments, "--base-margin");
    std::string lowered_margin = margin;
    std::ranges::transform(lowered_margin, lowered_margin.begin(), [](char character) {
        return static_cast<char>(character >= 'A' && character <= 'Z' ? character - 'A' + 'a' : character);
    });
    base.is_margin_auto = lowered_margin == "auto";
    if (!base.is_margin_auto) {
        const std::optional<int> studs = parse_whole_number(margin);
        if (!studs.has_value()) {
            throw OptionError(
                std::format("--base-margin must be \"auto\" or a whole number of studs, got '{}'", margin));
        }
        base.margin_studs = std::max(0, *studs);
    }
    base.min_tip_angle_degrees = arguments.decimal_number("--min-tip-angle");
    base.shape = text_of(arguments, "--base-shape");
    base.corner_radius_studs = std::max(0, arguments.whole_number("--base-radius"));
    base.colour_id = colour_id_of(text_of(arguments, "--base-color"));
    base.footprint_layers = std::max(0, arguments.whole_number("--base-from-layers"));
    for (const std::string& spec : arguments.texts("--base-zone")) {
        base.zones.push_back(parse_base_zone(spec));
    }
    base.zone_seed = arguments.whole_number("--base-seed");
    base.hidden_any_colour = !arguments.flag("--base-strict");
    base.fill_colour_ids = colour_ids_of(arguments.text("--base-fill-colors"));
    return base;
}

}  // namespace

BuildSettings settings_from_arguments(const ParsedArguments& arguments) {
    BuildSettings settings;
    BuildOptions& options = settings.options;
    options.voxel = voxel_options(arguments);
    options.colour = colour_options(arguments);
    options.shape = shape_options(arguments);
    options.packing = {.hidden_any_colour = !arguments.flag("--strict-hidden"),
                       .prefer_bricks = arguments.flag("--prefer-bricks"),
                       .harmonize_bricks = arguments.flag("--harmonize"),
                       .merge_plates = arguments.flag("--merge-plates"),
                       .anchor_floating = arguments.whole_number("--anchor-floating")};
    options.repair = repair_options(arguments);
    options.base = base_options(arguments);
    options.output = {.write_views = !arguments.flag("--no-views"),
                      .debug = arguments.flag("--debug"),
                      .make_pdf = arguments.flag("--pdf"),
                      .show_layer_below = !arguments.flag("--no-layer-below")};
    settings.input = {.glb_path = arguments.input(),
                      .target_studs = arguments.whole_number("--target-studs"),
                      .rotation = {.x_degrees = arguments.decimal_number("--rotate-x"),
                                   .y_degrees = arguments.decimal_number("--rotate-y"),
                                   .z_degrees = arguments.decimal_number("--rotate-z")},
                      .is_hollow = arguments.flag("--hollow")};
    settings.boxes_for_studs = arguments.optional_whole_number("--boxes-for-studs");
    settings.outdir = text_of(arguments, "--outdir");
    if (const auto stock = arguments.text("--stock"); stock.has_value() && !stock->empty()) {
        settings.stock_path = *stock;
    }
    settings.write_log = !arguments.flag("--no-log");
    settings.save_model_json = arguments.flag("--save-model-json");
    return settings;
}

}  // namespace itb::cli
