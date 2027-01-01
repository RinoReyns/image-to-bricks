#include "itb/cli/option_specs.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "itb/base/base_ties.hpp"
#include "itb/cli/python_text.hpp"
#include "itb/core/consts.hpp"
#include "itb/core/options.hpp"

namespace itb::cli {
namespace {

constexpr const char* BOX_METAVAR = "Z0:Z1,Y0:Y1,X0:X1";

/// The options that `--help` lists first (`COMMON_OPTIONS` of image_to_bricks/cli.py).
constexpr auto COMMON_OPTION_NAMES = std::to_array<std::string_view>({
    "--outdir",      "--target-studs", "--hollow",   "--rotate-x", "--rotate-y",   "--rotate-z",   "--colors",
    "--color-alias", "--paint",        "--front",    "--base",     "--base-color", "--base-shape", "--base-margin",
    "--stock",       "--pdf",          "--no-views", "--no-log",   "--save-model", "--debug",
});

/// An option without a value.
OptionSpec flag(std::string name, std::string help) {
    OptionSpec spec;
    spec.name = std::move(name);
    spec.kind = OptionKind::FLAG;
    spec.help = std::move(help);
    return spec;
}

/// An option with one value.
OptionSpec value(std::string name, ValueType type, std::string metavar, std::optional<std::string> default_text,
                 std::string help) {
    OptionSpec spec;
    spec.name = std::move(name);
    spec.kind = OptionKind::VALUE;
    spec.type = type;
    spec.metavar = std::move(metavar);
    spec.default_text = std::move(default_text);
    spec.help = std::move(help);
    return spec;
}

/// An option with one value from a fixed list.
OptionSpec choice(std::string name, std::vector<std::string> choices, std::optional<std::string> default_text,
                  std::string help) {
    OptionSpec spec = value(std::move(name), ValueType::TEXT, "", std::move(default_text), std::move(help));
    spec.choices = std::move(choices);
    return spec;
}

/// An option that may be given again and again.
OptionSpec list(std::string name, std::string metavar, std::string help) {
    OptionSpec spec = value(std::move(name), ValueType::TEXT, std::move(metavar), std::nullopt, std::move(help));
    spec.kind = OptionKind::LIST;
    return spec;
}

/// A number as text, the way Python writes it as a default.
template <typename Number>
std::string number(Number amount) {
    if constexpr (std::is_floating_point_v<Number>) {
        return python_float_repr(amount);
    } else {
        return std::format("{}", amount);
    }
}

/// The options about the input model, its size, its turn and the voxelisation.
void add_input_options(std::vector<OptionSpec>& specs) {
    specs.push_back(value("--outdir", ValueType::TEXT, "", "lego_output", "Output folder"));
    specs.push_back(value("--target-studs", ValueType::WHOLE_NUMBER, "", "32", "Width of the figure in studs"));
    specs.push_back(flag("--hollow", "Hollow out the cells that are inside the figure"));
    for (const char* axis : {"x", "y", "z"}) {
        specs.push_back(value(std::format("--rotate-{}", axis), ValueType::DECIMAL_NUMBER, "", "0.0",
                              std::format("Turn the model about {} by this many degrees", axis)));
    }
    specs.push_back(value("--voxel-box", ValueType::TEXT, BOX_METAVAR, std::nullopt,
                          "Region where --voxel-box-threshold replaces the thin threshold (a very thin blade)"));
    specs.push_back(
        value("--voxel-box-threshold", ValueType::DECIMAL_NUMBER, "", "0.02", "Thin threshold inside --voxel-box"));
    specs.push_back(value("--voxel-supersample", ValueType::WHOLE_NUMBER, "N", "1",
                          "Odd N (3 suits most): voxelise at N times the resolution; 1 = off"));
    specs.push_back(value("--voxel-threshold", ValueType::DECIMAL_NUMBER, "", number(DEFAULT_VOXEL_THRESHOLD),
                          "--voxel-supersample: share of a cell that must be inside to keep it"));
    specs.push_back(value("--voxel-thin-threshold", ValueType::DECIMAL_NUMBER, "", number(DEFAULT_THIN_VOXEL_THRESHOLD),
                          "--voxel-supersample: the same for thin parts"));
    specs.push_back(value("--boxes-for-studs", ValueType::WHOLE_NUMBER, "N", std::nullopt,
                          "The boxes were written for --target-studs N: scale them to the real size"));
}

/// The options about colours, clean-up, accents and paint.
void add_colour_options(std::vector<OptionSpec>& specs) {
    specs.push_back(value("--colors", ValueType::TEXT, "", std::nullopt,
                          "Colour names to allow, such as \"Orange,Black,Dark Red\""));
    specs.push_back(value("--color-alias", ValueType::TEXT, "", std::nullopt,
                          "Classify with one colour, build with another: \"Dark Red=Red\""));
    specs.push_back(
        value("--trim-colors", ValueType::TEXT, "", std::nullopt, "Thin trim colours that become one full ring"));
    specs.push_back(value("--trim-min-fraction", ValueType::DECIMAL_NUMBER, "", number(DEFAULT_TRIM_MIN_FRACTION),
                          "Share of the ring a trim must cover to be completed"));
    specs.push_back(list("--accent", "Z0:Z1,Y0:Y1,X0:X1=COLOUR:WxD[@ONLYCOLOUR][:note]",
                         "Swap the highest WxD plate in the box for a special part"));
    specs.push_back(value("--prop-box", ValueType::TEXT, BOX_METAVAR, std::nullopt,
                          "Add a post under the lowest hanging cell in the box"));
    specs.push_back(value("--prop-size", ValueType::WHOLE_NUMBER, "", number(DEFAULT_PROP_SIZE_STUDS),
                          "Edge of the post in studs"));
    specs.push_back(value("--prop-color", ValueType::TEXT, "", std::nullopt, "Colour of the post (default Black)"));
    specs.push_back(value("--color-groups", ValueType::WHOLE_NUMBER, "", number(DEFAULT_COLOUR_GROUPS),
                          "Colour groups of the surface; 0 = off"));
    specs.push_back(value("--smooth-iters", ValueType::WHOLE_NUMBER, "", number(DEFAULT_SMOOTH_ITERATIONS),
                          "Speckle clean-up passes; 0 = off"));
    specs.push_back(value("--absorb-min-region", ValueType::WHOLE_NUMBER, "", number(DEFAULT_ABSORB_MIN_REGION),
                          "Colour regions smaller than this are absorbed; 1 = off"));
    specs.push_back(value("--max-colors", ValueType::WHOLE_NUMBER, "", number(DEFAULT_MAX_COLOURS),
                          "Keep the N most used colours; 0 = no limit"));
    specs.push_back(value("--missing-rgb", ValueType::TEXT, "", std::nullopt,
                          "The \"no data\" grey of the mesh, such as 192,196,205"));
}

/// The options about holes, trim and small colour patches.
void add_colour_clean_up_options(std::vector<OptionSpec>& specs) {
    specs.push_back(value("--fill-pinholes", ValueType::NON_NEGATIVE_NUMBER, "N", "0",
                          "Close see-through holes of up to N cells; 0 = off"));
    specs.push_back(
        value("--trim-snap", ValueType::NON_NEGATIVE_NUMBER, "N", "0", "Snap trim to a ring within N layers; 0 = off"));
    specs.push_back(value("--trim-snap-similarity", ValueType::RATIO, "R", number(DEFAULT_TRIM_SNAP_MIN_AREA_RATIO),
                          "--trim-snap: smallest area ratio of the part that takes the ring; 0 = no check"));
    specs.push_back(flag("--open-gaps", "Remove single cells that stick into a gap"));
    specs.push_back(value("--despeckle", ValueType::NON_NEGATIVE_NUMBER, "N", "0",
                          "Lone colour patches of up to N cells take the neighbours' colour"));
    specs.push_back(value("--dark-enclaves", ValueType::NON_NEGATIVE_NUMBER, "N", "0",
                          "Regions of up to N cells inside a Black part become Black"));
    specs.push_back(value("--join-corners", ValueType::NON_NEGATIVE_NUMBER, "N", "0",
                          "Fill a cell between parts of up to N cells that touch at a corner"));
    specs.push_back(flag("--neutral-enclaves", "Light grey or white regions inside colour take that colour"));
    specs.push_back(list("--paint", "Z0:Z1,Y0:Y1,X0:X1=COLOUR", "Paint the visible cells of a box (real figure size)"));
    specs.push_back(list("--front-oval", "Z0:Z1,H0:H1=COLOUR,COLOUR,...", "Oval colour bands on the front"));
    specs.push_back(list("--paint-deep", "Z0:Z1,Y0:Y1,X0:X1=COLOUR", "Like --paint, with the hidden cells of the box"));
}

/// The options about the shape of the cells.
void add_shape_options(std::vector<OptionSpec>& specs) {
    specs.push_back(value("--thicken-box", ValueType::TEXT, BOX_METAVAR, std::nullopt,
                          "Make the 1-stud-wide parts in the box sturdier"));
    OptionSpec carve_gap = value("--carve-gap", ValueType::DECIMAL_NUMBER, "FROM TO", std::nullopt,
                                 "Separate a cape from the body between two height fractions");
    carve_gap.kind = OptionKind::PAIR;
    specs.push_back(std::move(carve_gap));
    specs.push_back(
        value("--carve-color", ValueType::TEXT, "", "Black", "Colour of the layer that separates, with --carve-gap"));
    specs.push_back(value("--shell", ValueType::WHOLE_NUMBER, "", "1", "With --hollow: wall thickness in studs"));
    specs.push_back(value("--ground-overhangs", ValueType::NON_NEGATIVE_NUMBER, "G", "0",
                          "Extend wall columns that start up to G plates in the air; 0 = off"));
    specs.push_back(value("--ground-min-column", ValueType::NON_NEGATIVE_NUMBER, "R",
                          number(DEFAULT_GROUND_MIN_COLUMN_PLATES),
                          "--ground-overhangs: shortest column that is extended"));
    specs.push_back(list("--drop-box", BOX_METAVAR, "Leave the cells of a box out of the figure"));
    specs.push_back(list("--thicken-sheet-box", BOX_METAVAR, "Give one-plate sheets in the box a second plate"));
    specs.push_back(choice("--sheet-dir", {"up", "down"}, "up", "--thicken-sheet-box: add the plate above or below"));
}

/// The options about packing, ties, re-tiling, clean-up and L pieces.
void add_packing_options(std::vector<OptionSpec>& specs) {
    specs.push_back(flag("--strict-hidden", "Hidden cells keep their colour"));
    specs.push_back(flag("--harmonize", "Unify colours inside each 3-plate band"));
    specs.push_back(flag("--prefer-bricks", "Use as many 3-plate bricks as possible"));
    specs.push_back(flag("--merge-plates", "Merge neighbouring plates that fill a standard plate"));
    OptionSpec anchor = choice("--anchor-floating", {"0", "1", "2"}, "0",
                               "Re-tile plates that hang in the air: 1 plates, 2 also bricks");
    anchor.metavar = "LEVEL";
    anchor.type = ValueType::WHOLE_NUMBER;
    specs.push_back(std::move(anchor));
    specs.push_back(flag("--cleanup-small", "Lossless re-tiling around 1x1 pieces"));
    specs.push_back(value("--cleanup-stacks", ValueType::WHOLE_NUMBER, "", "0",
                          "--cleanup-small: extra exact stacks allowed per group"));
    specs.push_back(value("--cleanup-seams", ValueType::WHOLE_NUMBER, "", "0",
                          "--cleanup-small: extra aligned seams allowed per group"));
    specs.push_back(flag("--use-l-pieces", "Swap small pieces for owned L pieces (needs --stock)"));
    specs.push_back(list("--l-skip-box", BOX_METAVAR, "--use-l-pieces never swaps pieces that touch the box"));
}

/// The options about the tie repair and the re-tiling around joints.
void add_tie_and_retile_options(std::vector<OptionSpec>& specs) {
    specs.push_back(flag("--no-ties", "Skip the tie repair"));
    specs.push_back(value("--tie-recolor", ValueType::WHOLE_NUMBER, "", number(DEFAULT_TIE_MAX_RECOLOURED_CELLS),
                          "Tie repair: visible cells a tie may recolour"));
    specs.push_back(value("--tie-min-hang", ValueType::WHOLE_NUMBER, "", number(DEFAULT_TIE_MIN_HANGING_PIECES),
                          "Tie repair: fix joints hanging at least this many pieces"));
    specs.push_back(value("--tie-drop", ValueType::WHOLE_NUMBER, "", number(DEFAULT_TIE_DROP_MAX_PIECES),
                          "Tie repair: remove floating groups of at most this many pieces"));
    specs.push_back(flag("--no-retile", "Skip the re-tiling around single-stud joints"));
    specs.push_back(value("--retile-box", ValueType::TEXT, BOX_METAVAR, std::nullopt,
                          "Re-tile only joints that start inside the box"));
    specs.push_back(value("--retile-reach", ValueType::WHOLE_NUMBER, "", number(DEFAULT_RETILE_REACH_STUDS),
                          "Re-tiling: window around the joint in studs"));
    specs.push_back(
        value("--retile-drop", ValueType::WHOLE_NUMBER, "", "1", "Re-tiling: pieces it may leave floating per joint"));
}

/// The options about the stand, the stock and the stability check.
void add_base_options(std::vector<OptionSpec>& specs) {
    OptionSpec base =
        value("--base", ValueType::WHOLE_NUMBER, "PLATES", "0", "Build on a stand of N plates (2 without a number)");
    base.kind = OptionKind::OPTIONAL_VALUE;
    base.const_text = "2";
    specs.push_back(std::move(base));
    specs.push_back(value("--base-bricks", ValueType::WHOLE_NUMBER, "N", "0",
                          "The lowest N bands of 3 base layers are bricks (--base at least 3N+1)"));
    specs.push_back(value("--base-hidden-layers", ValueType::WHOLE_NUMBER, "N", "0",
                          "Layered base: the lowest N layers are hidden plates"));
    specs.push_back(value("--base-sparse-layers", ValueType::WHOLE_NUMBER, "N", "0",
                          "With --base-hidden-layers: the lowest N of them are sparse tie layers"));
    specs.push_back(value("--base-tie-every", ValueType::WHOLE_NUMBER, "STUDS", number(base::BASE_TIE_EVERY),
                          "--base-sparse-layers: studs of seam per tie"));
    specs.push_back(value("--base-max-plate", ValueType::PLATE_SIZE, "WxD", std::nullopt,
                          "With --base-hidden-layers: largest plate (default 16x16)"));
    specs.push_back(
        value("--base-margin", ValueType::TEXT, "", "auto", "Studs of base around the footprint, or \"auto\""));
    specs.push_back(choice("--base-shape", {"rect", "rounded"}, "rect", "Outline of the base"));
    specs.push_back(value("--base-radius", ValueType::WHOLE_NUMBER, "", number(DEFAULT_CORNER_RADIUS_STUDS),
                          "Corner radius of the rounded base in studs"));
    specs.push_back(
        value("--base-color", ValueType::TEXT, "", colour_name(DEFAULT_BASE_COLOUR_ID), "Colour of the base"));
    specs.push_back(value("--base-layout", ValueType::TEXT, "FILE", "", "A hand-built base as a CSV file"));
    specs.push_back(value("--base-fill-colors", ValueType::TEXT, "COLOURS", "",
                          "With --stock: spare owned colours for short base pieces"));
}

/// The options about the footprint, the stock and the stability check.
void add_base_stock_options(std::vector<OptionSpec>& specs) {
    specs.push_back(value("--base-from-layers", ValueType::WHOLE_NUMBER, "", number(DEFAULT_FOOTPRINT_LAYERS),
                          "The footprint is the lowest N layers of the figure; 0 = all"));
    specs.push_back(value("--stock", ValueType::TEXT, "CSV", std::nullopt, "The pieces you own, as a CSV file"));
    specs.push_back(flag("--base-strict", "With --stock: the whole base keeps --base-color"));
    specs.push_back(value("--min-tip-angle", ValueType::DECIMAL_NUMBER, "", number(DEFAULT_MIN_TIP_ANGLE_DEGREES),
                          "Degrees the model may tilt before it tips"));
    specs.push_back(list("--base-zone", "COLOUR=pond:SIDE:PERCENT | COLOUR=path:SIDE:WIDTH",
                         "A pond or a path of one colour on the base"));
    specs.push_back(
        value("--base-seed", ValueType::SEED, "", "1", "Seed of the shapes of the base zones (0 to 2147483647)"));
}

/// The options about what is written.
void add_output_options(std::vector<OptionSpec>& specs) {
    specs.push_back(flag("--pdf", "Also write the instruction PDF"));
    specs.push_back(flag("--no-log", "Do not copy the console output to <outdir>/run_log.txt"));
    specs.push_back(flag("--no-layer-below", "Layer maps without the layer below"));
    specs.push_back(flag("--no-views", "Do not write the flat front, back, left and right views"));
    specs.push_back(
        flag("--save-model-json", "Also write <name>_model.json, the model file (not in model_to_bricks.py)"));
    specs.push_back(value("--font-dir", ValueType::TEXT, "DIR", std::nullopt,
                          "Folder of DejaVuSans.ttf, the font of the pictures (not in model_to_bricks.py; default: the "
                          "folder set when itb was built)"));
    specs.push_back(flag("--debug", "Accepted for compatibility; the debug images are not written by itb"));
    specs.push_back(flag("--save-model", "Accepted for compatibility; itb has no pickle file (see --save-model-json)"));
    specs.push_back(
        choice("--front", {"down", "up", "left", "right"}, std::nullopt, "Where the face looks to on the layer maps"));
}

/// The table, in the order of `model_to_bricks.py --help`.
std::vector<OptionSpec> build_option_specs() {
    std::vector<OptionSpec> specs;
    add_input_options(specs);
    add_colour_options(specs);
    add_colour_clean_up_options(specs);
    add_shape_options(specs);
    add_packing_options(specs);
    add_tie_and_retile_options(specs);
    add_base_options(specs);
    add_base_stock_options(specs);
    add_output_options(specs);
    for (OptionSpec& spec : specs) {
        spec.is_common = std::ranges::find(COMMON_OPTION_NAMES, spec.name) != COMMON_OPTION_NAMES.end();
    }
    return specs;
}

}  // namespace

const std::vector<OptionSpec>& option_specs() {
    static const std::vector<OptionSpec> ALL_SPECS = build_option_specs();
    return ALL_SPECS;
}

const OptionSpec* find_option_spec(const std::string& name) {
    const std::vector<OptionSpec>& specs = option_specs();
    const auto found = std::ranges::find(specs, name, &OptionSpec::name);
    return found == specs.end() ? nullptr : &*found;
}

}  // namespace itb::cli
