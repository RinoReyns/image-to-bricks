#include "itb/instructions/elevation.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "itb/core/consts.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/piece_cells.hpp"
#include "itb/instructions/drawing.hpp"
#include "itb/instructions/png_writer.hpp"
#include "itb/instructions/rgb_image.hpp"
#include "itb/instructions/text.hpp"
#include "itb/instructions/view_sides.hpp"

namespace itb::instructions {

namespace {

constexpr int LEFT_MARGIN_PIXELS = 34;  // room for the z labels
constexpr int TOP_MARGIN_PIXELS = 30;   // room for the title and the horizontal labels
constexpr int RIGHT_BOTTOM_PADDING_PIXELS = 6;
constexpr int CROP_PADDING_CELLS = 1;  // empty cells kept around the figure in a view
constexpr std::size_t MIN_COLUMNS_FOR_DIRECTION = 2;
constexpr int EMPTY_VIEW_WIDTH_PIXELS = 80;
constexpr int EMPTY_VIEW_HEIGHT_PIXELS = 40;
constexpr int TEXT_SIZE_PIXELS = 10;
constexpr int TITLE_X = 2;
constexpr int TITLE_Y = 2;
constexpr int Z_LABEL_EVERY_LAYERS = 5;
constexpr int Z_TICK_LENGTH_PIXELS = 3;
constexpr int Z_TICK_GAP_PIXELS = 1;
constexpr int Z_LABEL_X = 2;
constexpr int Z_LABEL_RAISE_PIXELS = 1;
constexpr int COLUMN_LABEL_X_OFFSET = 5;
constexpr int COLUMN_LABEL_Y = 16;
constexpr Rgb BACKGROUND{.red = 255, .green = 255, .blue = 255};
constexpr Rgb TEXT_COLOUR{.red = 0, .green = 0, .blue = 0};
constexpr Rgb CELL_OUTLINE{.red = 80, .green = 80, .blue = 80};
constexpr Rgb UNKNOWN_COLOUR_RGB{.red = 255, .green = 0, .blue = 255};

/// Python's `LEGO_RGB.get(colour_id, UNKNOWN_COLOUR_RGB)`: the palette's own colour (Black is navy), magenta for an id
/// outside the palette.
Rgb view_colour(int colour_id) {
    const PaletteColour* palette_colour = find_palette_colour(colour_id);
    if (palette_colour == nullptr) {
        return UNKNOWN_COLOUR_RGB;
    }
    return {.red = palette_colour->rgb.red, .green = palette_colour->rgb.green, .blue = palette_colour->rgb.blue};
}

std::string_view side_text(FigureSide side) {
    switch (side) {
        case FigureSide::FRONT:
            return "front (face)";
        case FigureSide::BACK:
            return "back";
        case FigureSide::LEFT:
            return "left side";
        case FigureSide::RIGHT:
            return "right side";
    }
    throw Error("unknown figure side");
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters): a count and a cut, named at every call
std::size_t cells_after(std::size_t count, int cut) {
    const auto cut_cells = static_cast<std::size_t>(std::max(cut, 0));
    return count > cut_cells ? count - cut_cells : 0;
}

/// The cube cut by a FigureCrop, with the sizes of its three axes.
class CubeView {
public:
    CubeView(const Grid3D<std::int32_t>& cube, const FigureCrop& crop) : cube_(&cube), crop_(crop) {}

    [[nodiscard]] std::size_t layers() const {
        return cells_after(cube_->shape().layers, crop_.base_layers);
    }
    [[nodiscard]] std::size_t rows() const {
        return cells_after(cube_->shape().rows, crop_.margin);
    }
    [[nodiscard]] std::size_t columns() const {
        return cells_after(cube_->shape().columns, crop_.margin);
    }
    [[nodiscard]] std::int32_t at(std::size_t z, std::size_t y, std::size_t x) const {
        return cube_->at({
            .z = z + static_cast<std::size_t>(crop_.base_layers),
            .y = y + static_cast<std::size_t>(crop_.margin),
            .x = x + static_cast<std::size_t>(crop_.margin),
        });
    }

private:
    const Grid3D<std::int32_t>* cube_;
    FigureCrop crop_;
};

/// The line of sight of one picture column: which cells it crosses and from which end the camera looks.
struct LineOfSight {
    bool along_y = true;          ///< the camera looks along y (the picture's columns are x)
    bool from_high_depth = true;  ///< the camera stands at the high end of the depth axis
    bool reversed_columns = false;
};

LineOfSight line_of_sight(GroundVector camera_side) {
    LineOfSight line;
    line.along_y = camera_side.x == 0;
    line.from_high_depth = (line.along_y ? camera_side.y : camera_side.x) > 0;
    const GroundVector right = screen_right_vector(camera_side);
    line.reversed_columns = (line.along_y ? right.x : right.y) < 0;
    return line;
}

std::int32_t nearest_colour(const CubeView& view, const LineOfSight& line, std::size_t z, std::size_t horizontal) {
    const std::size_t depth_count = line.along_y ? view.rows() : view.columns();
    for (std::size_t step = 0; step < depth_count; ++step) {
        const std::size_t depth = line.from_high_depth ? depth_count - 1 - step : step;
        const std::int32_t colour = line.along_y ? view.at(z, depth, horizontal) : view.at(z, horizontal, depth);
        if (colour > 0) {
            return colour;
        }
    }
    return 0;
}

/// The rows and columns of a projection that show something, with one empty cell kept around.
struct ShownBox {
    std::size_t first_column = 0;
    std::size_t last_column = 0;
    std::size_t lowest_row = 0;
    std::size_t highest_row = 0;
};

/// The box grown to hold one more cell.
ShownBox grown_to_hold(const std::optional<ShownBox>& box, std::size_t row, std::size_t column) {
    if (!box) {
        return {.first_column = column, .last_column = column, .lowest_row = row, .highest_row = row};
    }
    return {
        .first_column = std::min(box->first_column, column),
        .last_column = std::max(box->last_column, column),
        .lowest_row = box->lowest_row,
        .highest_row = std::max(box->highest_row, row),
    };
}

/// The box with the empty cells around it that Python keeps, as far as the projection reaches.
ShownBox padded(const ShownBox& box, const Projection& projection) {
    const auto padding = static_cast<std::size_t>(CROP_PADDING_CELLS);
    return {
        .first_column = box.first_column > padding ? box.first_column - padding : 0,
        .last_column = std::min(box.last_column + padding, projection.columns - 1),
        .lowest_row = box.lowest_row > padding ? box.lowest_row - padding : 0,
        .highest_row = std::min(box.highest_row + padding, projection.rows - 1),
    };
}

/// The box grown to hold the cells that show something in one row.
std::optional<ShownBox> grown_over_row(std::optional<ShownBox> box, const Projection& projection, std::size_t row) {
    for (std::size_t column = 0; column < projection.columns; ++column) {
        if (face_at(projection, row, column) > 0) {
            box = grown_to_hold(box, row, column);
        }
    }
    return box;
}

std::optional<ShownBox> shown_box(const Projection& projection) {
    std::optional<ShownBox> box;
    for (std::size_t row = 0; row < projection.rows; ++row) {
        box = grown_over_row(box, projection, row);
    }
    if (!box) {
        return std::nullopt;
    }
    return padded(*box, projection);
}

int pixel_of(std::size_t count) {
    return static_cast<int>(count);
}

/// Where the cells of a view are painted: the pixel row of the top of the highest shown layer.
class ViewLayout {
public:
    explicit ViewLayout(const ShownBox& box) : box_(box) {}

    [[nodiscard]] const ShownBox& box() const {
        return box_;
    }
    [[nodiscard]] int column_left(std::size_t column) const {
        return LEFT_MARGIN_PIXELS + ((pixel_of(column) - pixel_of(box_.first_column)) * PIXELS_PER_STUD);
    }
    [[nodiscard]] int row_top(std::size_t row) const {
        return TOP_MARGIN_PIXELS + ((pixel_of(box_.highest_row) - pixel_of(row)) * PIXELS_PER_PLATE);
    }

private:
    ShownBox box_;
};

void draw_cells(RgbImage& image, const Projection& projection, const ViewLayout& layout, std::size_t row) {
    const int top = layout.row_top(row);
    for (std::size_t column = layout.box().first_column; column <= layout.box().last_column; ++column) {
        const std::int32_t colour_id = face_at(projection, row, column);
        if (colour_id <= 0) {
            continue;
        }
        const int left = layout.column_left(column);
        const BoxStyle style = with_outline(filled_box_style(view_colour(colour_id)), CELL_OUTLINE, 1);
        draw_rectangle(image,
                       {
                           .left = left,
                           .top = top,
                           .right = left + PIXELS_PER_STUD - 1,
                           .bottom = top + PIXELS_PER_PLATE - 1,
                       },
                       style);
    }
}

void draw_z_label(RgbImage& image, const Font& font, const ViewLayout& layout, std::size_t row) {
    if (row % Z_LABEL_EVERY_LAYERS != 0) {
        return;
    }
    const int middle = layout.row_top(row) + (PIXELS_PER_PLATE / 2);
    draw_line(image, {.x = LEFT_MARGIN_PIXELS - Z_TICK_LENGTH_PIXELS - Z_TICK_GAP_PIXELS, .y = middle},
              {.x = LEFT_MARGIN_PIXELS - Z_TICK_GAP_PIXELS, .y = middle}, TEXT_COLOUR, 1);
    font.draw(image, {.x = Z_LABEL_X, .y = layout.row_top(row) - Z_LABEL_RAISE_PIXELS}, std::to_string(row),
              TEXT_COLOUR, TEXT_SIZE_PIXELS);
}

}  // namespace

std::int32_t face_at(const Projection& projection, std::size_t row, std::size_t column) {
    return projection.face_ids.at((row * projection.columns) + column);
}

namespace {

GridShape shape_around(const std::vector<PlacedBrick>& bricks) {
    GridShape shape{.layers = 0, .rows = 0, .columns = 0};
    for (const PlacedBrick& brick : bricks) {
        shape.layers = std::max(shape.layers, static_cast<std::size_t>(brick.z + brick.h_plates));
        shape.rows = std::max(shape.rows, static_cast<std::size_t>(brick.y + brick.d));
        shape.columns = std::max(shape.columns, static_cast<std::size_t>(brick.x + brick.w));
    }
    return shape;
}

void paint_piece(std::vector<std::int32_t>& cells, const GridShape& shape, const PlacedBrick& brick) {
    for (const Stud stud : piece_cells(brick)) {
        for (int z = brick.z; z < brick.z + brick.h_plates; ++z) {
            cells.at(ravel_index(
                {
                    .z = static_cast<std::size_t>(z),
                    .y = static_cast<std::size_t>(stud.y),
                    .x = static_cast<std::size_t>(stud.x),
                },
                shape)) = brick.colour;
        }
    }
}

}  // namespace

Grid3D<std::int32_t> colour_cube(const std::vector<PlacedBrick>& bricks) {
    if (bricks.empty()) {
        throw Error("a model without pieces has no views");
    }
    const GridShape shape = shape_around(bricks);
    std::vector<std::int32_t> cells(shape.layers * shape.rows * shape.columns, 0);
    for (const PlacedBrick& brick : bricks) {
        paint_piece(cells, shape, brick);
    }
    return {shape, std::move(cells)};
}

Projection project_nearest(const Grid3D<std::int32_t>& figure_cube, const FigureCrop& crop, GroundVector camera_side) {
    const CubeView view(figure_cube, crop);
    const LineOfSight line = line_of_sight(camera_side);
    Projection projection;
    projection.rows = view.layers();
    projection.columns = line.along_y ? view.columns() : view.rows();
    projection.horizontal_axis = line.along_y ? 'x' : 'y';
    projection.face_ids.assign(projection.rows * projection.columns, 0);
    for (std::size_t column = 0; column < projection.columns; ++column) {
        const std::size_t horizontal = line.reversed_columns ? projection.columns - 1 - column : column;
        projection.column_coordinates.push_back(static_cast<int>(horizontal));
        for (std::size_t z = 0; z < projection.rows; ++z) {
            projection.face_ids.at((z * projection.columns) + column) = nearest_colour(view, line, z, horizontal);
        }
    }
    return projection;
}

std::string describe_view(FigureSide side, GroundVector camera_side, const Projection& projection) {
    const char depth_axis = projection.horizontal_axis == 'x' ? 'y' : 'x';
    const int camera_sign = depth_axis == 'y' ? camera_side.y : camera_side.x;
    const std::vector<int>& coordinates = projection.column_coordinates;
    const bool increasing = coordinates.size() < MIN_COLUMNS_FOR_DIRECTION || coordinates.at(1) > coordinates.at(0);
    return std::format("{} view = the figure's {}, camera at {} {}; horizontal = {} ({} to the right), vertical = z",
                       side_name(side), side_text(side), camera_sign > 0 ? "high" : "low", depth_axis,
                       projection.horizontal_axis, increasing ? "increasing" : "decreasing");
}

RgbImage render_view(const Grid3D<std::int32_t>& cube, const ViewRequest& request, const Font& font) {
    const GroundVector camera_side = side_vector(request.side, front_or_default(request.front));
    const Projection projection = project_nearest(cube, request.crop, camera_side);
    const std::optional<ShownBox> box = shown_box(projection);
    if (!box) {
        return {EMPTY_VIEW_WIDTH_PIXELS, EMPTY_VIEW_HEIGHT_PIXELS, BACKGROUND};
    }
    const ViewLayout layout(*box);
    RgbImage image(LEFT_MARGIN_PIXELS + ((pixel_of(box->last_column - box->first_column) + 1) * PIXELS_PER_STUD) +
                       RIGHT_BOTTOM_PADDING_PIXELS,
                   TOP_MARGIN_PIXELS + ((pixel_of(box->highest_row - box->lowest_row) + 1) * PIXELS_PER_PLATE) +
                       RIGHT_BOTTOM_PADDING_PIXELS,
                   BACKGROUND);
    font.draw(image, {.x = TITLE_X, .y = TITLE_Y}, describe_view(request.side, camera_side, projection), TEXT_COLOUR,
              TEXT_SIZE_PIXELS);
    for (std::size_t row = box->lowest_row; row <= box->highest_row; ++row) {
        draw_cells(image, projection, layout, row);
        draw_z_label(image, font, layout, row);
    }
    for (std::size_t column = box->first_column; column <= box->last_column; ++column) {
        font.draw(image, {.x = layout.column_left(column) + COLUMN_LABEL_X_OFFSET, .y = COLUMN_LABEL_Y},
                  std::to_string(projection.column_coordinates.at(column)), TEXT_COLOUR, TEXT_SIZE_PIXELS);
    }
    return image;
}

std::vector<std::filesystem::path> save_elevations(const LegoModel& model, const std::filesystem::path& outdir,
                                                   std::string_view model_name, int margin, const Font& font) {
    const Grid3D<std::int32_t> cube = colour_cube(model.bricks);
    std::vector<std::filesystem::path> paths;
    for (const FigureSide side : FIGURE_SIDES) {
        const ViewRequest request{
            .side = side,
            .crop = {.base_layers = model.base_layers, .margin = margin},
            .front = model.front ? std::optional<std::string_view>{*model.front} : std::nullopt,
        };
        paths.push_back(outdir / std::format("{}_view_{}.png", model_name, side_name(side)));
        write_png(paths.back(), render_view(cube, request, font));
    }
    return paths;
}

}  // namespace itb::instructions
