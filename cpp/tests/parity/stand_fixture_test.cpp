// P6.1: the stand as cells (image_to_bricks/base/stand.py `add_base`): the padded grid, colours and visible cells and
// the outline, from the recorded `add_base` call of each golden build (robot, frog, bear) and from the cells that the
// option sets of the packing chain hold after the stand (the figure is cut back out of them: its layers above the
// stand, inside the margin). Those option sets have a rounded stand, ponds and paths with seeds, and a layered base.
// P6.4: the automatic margin (`choose_base_margin`, the stability check of trial stands), from the recorded call of
// each golden build and for the option sets with --base-margin auto (the default). Everything is exact (PLAN.md
// 4.2.1, "P6 base").

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/base/stand.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"
#include "parity/fixture.hpp"
#include "parity/grid_checks.hpp"
#include "parity/metric.hpp"
#include "parity/options_json.hpp"

namespace {

using itb::Grid3D;
using itb::parity::Fixture;
using itb::parity::VoxelCheck;
using Json = nlohmann::json;

constexpr std::string_view PARITY_DATA_DIR = ITB_PARITY_DATA_DIR;
constexpr std::string_view BASE_PHASE = "P6 base";
constexpr std::string_view PACKING_CHAIN_FOLDER = "packing_chain";
constexpr auto GOLDEN_MODELS = std::to_array<std::string_view>({"robot", "frog", "bear"});

/// The stand's settings of a recorded call or case: BuildOptions() with the recorded changes.
/// @param base the recorded settings of the stand (`base`), or only the changed ones.
/// @return the stand's settings.
itb::BaseOptions read_base(const Json& base) {
    Json options = itb::parity::write_build_options(itb::BuildOptions{});
    options.update(Json{{"base", base}}, true);
    return itb::parity::read_build_options(options).base;
}

/// Appends the cells of one layer window, row by row.
/// @param values the values so far, extended.
/// @param grid [z, y, x] the grid.
/// @param origin the layer and the first row and column of the window.
/// @param part the shape of the window.
void append_window(std::vector<std::uint8_t>& values, const Grid3D<std::uint8_t>& grid, const itb::GridIndex& origin,
                   const itb::GridShape& part) {
    for (std::size_t y = 0; y < part.rows; ++y) {
        for (std::size_t x = 0; x < part.columns; ++x) {
            values.push_back(grid.at({.z = origin.z, .y = origin.y + y, .x = origin.x + x}));
        }
    }
}

/// The cells of a grid inside a window: the layers from `first_layer`, and the rows and columns without `margin` on
/// every side.
/// @param grid [z, y, x] the grid.
/// @param first_layer the first layer kept.
/// @param margin the studs cut from every side.
/// @return the cells kept.
Grid3D<std::uint8_t> figure_part(const Grid3D<std::uint8_t>& grid, std::size_t first_layer, std::size_t margin) {
    const itb::GridShape& shape = grid.shape();
    const itb::GridShape part{
        .layers = shape.layers - first_layer,
        .rows = shape.rows - (2 * margin),
        .columns = shape.columns - (2 * margin),
    };
    std::vector<std::uint8_t> values;
    values.reserve(part.layers * part.rows * part.columns);
    for (std::size_t z = 0; z < part.layers; ++z) {
        append_window(values, grid, {.z = z + first_layer, .y = margin, .x = margin}, part);
    }
    return {part, std::move(values)};
}

/// The outline of a recorded `add_base` call: a two-dimensional array, read as a grid of one layer.
/// @param stage the recorded call.
/// @param entry the array's entry.
/// @return [1, y, x] the outline.
Grid3D<std::uint8_t> read_outline(const Fixture& stage, const Json& entry) {
    itb::parity::FixtureArray<std::uint8_t> array = stage.read_array<std::uint8_t>(entry);
    return {{.layers = 1, .rows = array.shape.at(0), .columns = array.shape.at(1)}, std::move(array.values)};
}

/// Prints the metric of the automatic margin and expects Python's.
/// @param check the phase and case.
/// @param expected Python's margin.
/// @param actual the C++ margin.
void expect_margin(const VoxelCheck& check, int expected, int actual) {
    itb::parity::print_metric_line({
        .phase = check.phase,
        .case_name = check.case_name,
        .what = "automatic base margin",
        .metric = "studs differing",
        .value = std::abs(static_cast<double>(actual - expected)),
        .tolerance = 0.0,
    });
    EXPECT_EQ(actual, expected) << check.case_name;
}

/// Checks the four arrays of `add_base` against the recorded ones.
/// @param check the phase and case.
/// @param actual what the C++ code made.
/// @param expected the recorded grid, colours, visible cells and outline.
void check_stand(const VoxelCheck& check, const itb::base::StandGrids& actual,
                 const std::array<Grid3D<std::uint8_t>, 4>& expected) {
    itb::parity::check_cells(check, "grid after add_base", expected.at(0), actual.grid);
    itb::parity::check_cells(check, "colours after add_base", expected.at(1), actual.colours);
    itb::parity::check_cells(check, "visible cells after add_base", expected.at(2), actual.visible);
    itb::parity::check_cells(check, "outline of add_base", expected.at(3), actual.outline);
}

TEST(StandFixture, TheGoldenBuildsGetTheirStand) {
    for (const std::string_view model_name : GOLDEN_MODELS) {
        const Fixture stage(std::filesystem::path(PARITY_DATA_DIR) / model_name, "add_base");
        const Json& inputs = stage.inputs();
        const itb::base::StandGrids actual = itb::base::add_base(
            stage.read_grid<std::uint8_t>(inputs.at("grid")), stage.read_grid<std::uint8_t>(inputs.at("voxel_colours")),
            stage.read_grid<std::uint8_t>(inputs.at("visible")), read_base(inputs.at("base")));
        const Json& output = stage.output();
        check_stand({.phase = BASE_PHASE, .case_name = model_name}, actual,
                    {
                        stage.read_grid<std::uint8_t>(output.at(0)),
                        stage.read_grid<std::uint8_t>(output.at(1)),
                        stage.read_grid<std::uint8_t>(output.at(2)),
                        read_outline(stage, output.at(3)),
                    });
    }
}

TEST(StandFixture, TheCellsOfTheOptionSetsGetTheirStand) {
    const std::filesystem::path folder = std::filesystem::path(PARITY_DATA_DIR) / PACKING_CHAIN_FOLDER;
    std::size_t with_stand = 0;
    for (const std::string& case_name : Fixture::case_names(folder)) {
        const Fixture fixture(folder, case_name);
        const Json& inputs = fixture.inputs();
        const int base_layers = inputs.value("base_layers", 0);
        if (base_layers == 0) {
            continue;
        }
        ++with_stand;
        const itb::BaseOptions base = read_base(inputs.at("options").value("base", Json::object()));
        const auto layers = static_cast<std::size_t>(base_layers);
        const auto margin = static_cast<std::size_t>(base.margin_studs);
        const Grid3D<std::uint8_t> grid = fixture.read_grid<std::uint8_t>(inputs.at("grid"));
        const Grid3D<std::uint8_t> colours = fixture.read_grid<std::uint8_t>(inputs.at("colours"));
        const Grid3D<std::uint8_t> visible = fixture.read_grid<std::uint8_t>(inputs.at("visible"));
        const itb::base::StandGrids actual =
            itb::base::add_base(figure_part(grid, layers, margin), figure_part(colours, layers, margin),
                                figure_part(visible, layers, margin), base);
        const VoxelCheck check{.phase = BASE_PHASE, .case_name = case_name};
        itb::parity::check_cells(check, "grid after add_base", grid, actual.grid);
        itb::parity::check_cells(check, "colours after add_base", colours, actual.colours);
        itb::parity::check_cells(check, "visible cells after add_base", visible, actual.visible);
    }
    EXPECT_GE(with_stand, 6U);
}

TEST(StandFixture, TheGoldenBuildsChooseTheirAutomaticMargin) {
    for (const std::string_view model_name : GOLDEN_MODELS) {
        const Fixture stage(std::filesystem::path(PARITY_DATA_DIR) / model_name, "choose_base_margin");
        const Json& inputs = stage.inputs();
        const itb::base::AutomaticMargin margin = itb::base::choose_base_margin(
            stage.read_grid<std::uint8_t>(inputs.at("grid")), read_base(inputs.at("base")));
        expect_margin({.phase = BASE_PHASE, .case_name = model_name}, stage.output().get<int>(), margin.margin_studs);
    }
}

TEST(StandFixture, TheOptionSetsWithAnAutomaticMarginChooseIt) {
    const std::filesystem::path folder = std::filesystem::path(PARITY_DATA_DIR) / PACKING_CHAIN_FOLDER;
    std::size_t automatic = 0;
    for (const std::string& case_name : Fixture::case_names(folder)) {
        const Fixture fixture(folder, case_name);
        const Json& inputs = fixture.inputs();
        const itb::BaseOptions base = read_base(inputs.at("options").value("base", Json::object()));
        if (!base.is_margin_auto || base.plates == 0) {
            continue;
        }
        ++automatic;
        const Grid3D<std::uint8_t> grid = fixture.read_grid<std::uint8_t>(inputs.at("grid"));
        const Grid3D<std::uint8_t> figure =
            figure_part(grid, static_cast<std::size_t>(inputs.at("base_layers").get<int>()),
                        static_cast<std::size_t>(base.margin_studs));
        expect_margin({.phase = BASE_PHASE, .case_name = case_name}, base.margin_studs,
                      itb::base::choose_base_margin(figure, base).margin_studs);
    }
    EXPECT_GE(automatic, 5U);
}

}  // namespace
