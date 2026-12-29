#include "itb/instructions/iso_render.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "itb/core/consts.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/instructions/drawing.hpp"
#include "itb/instructions/rgb_image.hpp"
#include "itb/instructions/text.hpp"
#include "itb/instructions/view_sides.hpp"

namespace itb::instructions {

namespace {

constexpr int ISO_MARGIN_PIXELS = 10;
constexpr int ISO_TITLE_ROW_PIXELS = 34;
constexpr int ISO_TITLE_TEXT_SIZE = 24;
constexpr int ISO_TITLE_TOP = 4;
constexpr double HALF_CELL = 0.5;
constexpr double Z_SCALE = PLATE_MM / STUD_MM;  // one plate is 0.4 of a stud
constexpr double HALF_TURN_DEGREES = 180.0;
constexpr int FACE_CORNERS = 4;
constexpr double MAX_CHANNEL = 255.0;
constexpr Rgb BLACK_TEXT{.red = 0, .green = 0, .blue = 0};

struct Vec3 {
    double x = 0;
    double y = 0;
    double z = 0;
};

double dot(const Vec3& first, const Vec3& second) {
    return ((first.x * second.x) + (first.y * second.y)) + (first.z * second.z);
}

Vec3 cross(const Vec3& first, const Vec3& second) {
    return {
        .x = (first.y * second.z) - (first.z * second.y),
        .y = (first.z * second.x) - (first.x * second.z),
        .z = (first.x * second.y) - (first.y * second.x),
    };
}

/// The unit vectors of the isometric camera: forward (camera to scene), right and up.
struct Camera {
    Vec3 forward;
    Vec3 right;
    Vec3 up;
};

Camera camera_at(double elevation_degrees) {
    const double elevation = elevation_degrees * (std::numbers::pi / HALF_TURN_DEGREES);
    const double root_half = std::sqrt(HALF_CELL);
    const Vec3 forward{
        .x = std::cos(elevation) * root_half,
        .y = std::cos(elevation) * root_half,
        .z = -std::sin(elevation),
    };
    const Vec3 right{.x = root_half, .y = -root_half, .z = 0.0};
    return {.forward = forward, .right = right, .up = cross(right, forward)};
}

/// One of the three kinds of visible faces: the cell across it, and its corners in cell units.
using CellStep = std::array<int, 3>;

struct FaceKind {
    CellStep neighbour;
    std::array<CellStep, FACE_CORNERS> corners;
    double shade;
};

constexpr std::array<FaceKind, 3> FACE_KINDS{
    {
        {.neighbour = {-1, 0, 0}, .corners = {{{0, 0, 0}, {0, 1, 0}, {0, 1, 1}, {0, 0, 1}}}, .shade = 0.80},  // left
        {.neighbour = {0, -1, 0}, .corners = {{{0, 0, 0}, {1, 0, 0}, {1, 0, 1}, {0, 0, 1}}}, .shade = 0.62},  // right
        {.neighbour = {0, 0, 1}, .corners = {{{0, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 1, 1}}}, .shade = 1.0},    // top
    },
};

/// The scene turned by `turns` quarter turns about the vertical axis (`np.rot90(..., axes=(0, 1))` of the [x, y, z]
/// array), read through the turn instead of copied.
class TurnedScene {
public:
    TurnedScene(const GridShape& shape, int turns) : shape_(shape), turns_(turns) {}

    [[nodiscard]] std::array<std::size_t, 3> size() const {
        const bool swapped = turns_ % 2 == 1;
        return {swapped ? shape_.rows : shape_.columns, swapped ? shape_.columns : shape_.rows, shape_.layers};
    }

    /// @return the cell of the original grid that the turned cell (x, y, z) shows
    [[nodiscard]] GridIndex source(std::size_t x, std::size_t y, std::size_t z) const {
        const std::size_t last_x = shape_.columns - 1;
        const std::size_t last_y = shape_.rows - 1;
        switch (turns_) {
            case 0:
                return {.z = z, .y = y, .x = x};
            case 1:
                return {.z = z, .y = last_y - x, .x = y};
            case 2:
                return {.z = z, .y = last_y - y, .x = last_x - x};
            default:
                return {.z = z, .y = x, .x = last_x - y};
        }
    }

private:
    GridShape shape_;
    int turns_;
};

/// A cell index that may lie outside the turned scene (a face's neighbour).
struct SignedCell {
    long x;
    long y;
    long z;
};

bool inside(const std::array<std::size_t, 3>& size, const SignedCell& cell) {
    return cell.x >= 0 && cell.y >= 0 && cell.z >= 0 && std::cmp_less(cell.x, size.at(0)) &&
           std::cmp_less(cell.y, size.at(1)) && std::cmp_less(cell.z, size.at(2));
}

/// What the faces need to ask about the turned scene.
class SceneQuery {
public:
    SceneQuery(const VoxelScene& scene, int turns) : scene_(&scene), turned_(scene.filled.shape(), turns) {}

    [[nodiscard]] std::array<std::size_t, 3> size() const {
        return turned_.size();
    }
    [[nodiscard]] bool filled(const SignedCell& cell) const {
        return inside(turned_.size(), cell) && scene_->filled.at(source_of(cell)) != 0;
    }
    [[nodiscard]] std::int32_t piece_id(const SignedCell& cell) const {
        if (!scene_->piece_ids || !inside(turned_.size(), cell)) {
            return 0;
        }
        return scene_->piece_ids->at(source_of(cell));
    }
    [[nodiscard]] Rgb colour(const SignedCell& cell) const {
        const GridShape& shape = scene_->filled.shape();
        const GridIndex index = source_of(cell);
        return scene_->colours.at(ravel_index(index, shape));
    }

private:
    [[nodiscard]] GridIndex source_of(const SignedCell& cell) const {
        return turned_.source(static_cast<std::size_t>(cell.x), static_cast<std::size_t>(cell.y),
                              static_cast<std::size_t>(cell.z));
    }

    const VoxelScene* scene_;
    TurnedScene turned_;
};

/// Where the model sits in the picture: the scale and the pixel position of the origin.
struct ScreenFrame {
    int width_pixels = 1;
    int height_pixels = 1;
    double origin_x = 0;
    double origin_y = 0;
};

Vec3 scaled(const Vec3& point) {
    return {.x = point.x, .y = point.y, .z = point.z * Z_SCALE};
}

/// The extent of the scene's bounding box on the screen, in cell units.
class ScreenBounds {
public:
    void include(double screen_x, double screen_y) {
        low_x_ = std::min(low_x_, screen_x);
        high_x_ = std::max(high_x_, screen_x);
        low_y_ = std::min(low_y_, screen_y);
        high_y_ = std::max(high_y_, screen_y);
    }

    [[nodiscard]] double low_x() const {
        return low_x_;
    }
    [[nodiscard]] double low_y() const {
        return low_y_;
    }
    [[nodiscard]] double width() const {
        return high_x_ - low_x_;
    }
    [[nodiscard]] double height() const {
        return high_y_ - low_y_;
    }

private:
    double low_x_ = std::numeric_limits<double>::infinity();
    double high_x_ = -std::numeric_limits<double>::infinity();
    double low_y_ = std::numeric_limits<double>::infinity();
    double high_y_ = -std::numeric_limits<double>::infinity();
};

/// The eight corners of the box, one bit of `corner` for each axis (the order does not matter for a bounding box).
ScreenBounds bounds_of_box(const std::array<std::size_t, 3>& frame_size, const Camera& camera) {
    constexpr unsigned CORNERS = 8;
    const auto extent = [&frame_size](unsigned corner, std::size_t axis, unsigned bit) {
        return (corner & bit) != 0 ? static_cast<double>(frame_size.at(axis)) : 0.0;
    };
    ScreenBounds bounds;
    for (unsigned corner = 0; corner < CORNERS; ++corner) {
        const Vec3 point = scaled({.x = extent(corner, 0, 1U), .y = extent(corner, 1, 2U), .z = extent(corner, 2, 4U)});
        bounds.include(dot(point, camera.right), -dot(point, camera.up));
    }
    return bounds;
}

ScreenFrame screen_frame(const std::array<std::size_t, 3>& frame_size, const Camera& camera, const IsoView& iso) {
    const ScreenBounds bounds = bounds_of_box(frame_size, camera);
    const int title_height = iso.title ? ISO_TITLE_ROW_PIXELS : 0;
    const double pixels = iso.pixels_per_stud;
    return {
        .width_pixels = static_cast<int>(bounds.width() * pixels) + (2 * ISO_MARGIN_PIXELS),
        .height_pixels = static_cast<int>(bounds.height() * pixels) + (2 * ISO_MARGIN_PIXELS) + title_height,
        .origin_x = (-bounds.low_x() * pixels) + ISO_MARGIN_PIXELS,
        .origin_y = (-bounds.low_y() * pixels) + ISO_MARGIN_PIXELS + title_height,
    };
}

/// A face that can be seen: its screen corners, colour, depth and which edges lie inside one piece.
struct VisibleFace {
    std::array<PixelPosition, FACE_CORNERS> corners;
    Rgb fill;
    double depth = 0;
    std::array<bool, FACE_CORNERS> hidden_edge{};
};

int sign_of(double value) {
    return static_cast<int>(value > 0) - static_cast<int>(value < 0);
}

/// Python's `_face_edge_directions`: the step to the cell across each edge of a face, in the face's plane.
std::array<CellStep, FACE_CORNERS> edge_directions(const FaceKind& kind) {
    std::array<double, 3> centre{};
    for (const auto& corner : kind.corners) {
        for (std::size_t axis = 0; axis < 3; ++axis) {
            centre.at(axis) += corner.at(axis);
        }
    }
    std::array<CellStep, FACE_CORNERS> directions{};
    for (std::size_t edge = 0; edge < FACE_CORNERS; ++edge) {
        const auto& start_corner = kind.corners.at(edge);
        const auto& end_corner = kind.corners.at((edge + 1) % FACE_CORNERS);
        for (std::size_t axis = 0; axis < 3; ++axis) {
            const double midpoint =
                (static_cast<double>(start_corner.at(axis)) + static_cast<double>(end_corner.at(axis))) / 2;
            directions.at(edge).at(axis) = sign_of(midpoint - (centre.at(axis) / FACE_CORNERS));
        }
    }
    return directions;
}

SignedCell shifted(const SignedCell& cell, const CellStep& step) {
    return {.x = cell.x + step.at(0), .y = cell.y + step.at(1), .z = cell.z + step.at(2)};
}

/// Python's `_hidden_face_edges` for one face: the edge is inside one piece when the cell across it has the same face
/// visible and belongs to the same piece.
std::array<bool, FACE_CORNERS> hidden_edges(const SceneQuery& scene, const SignedCell& cell, const FaceKind& kind,
                                            const std::array<CellStep, FACE_CORNERS>& directions) {
    std::array<bool, FACE_CORNERS> hidden{};
    const std::int32_t own_id = scene.piece_id(cell);
    for (std::size_t edge = 0; edge < FACE_CORNERS; ++edge) {
        const SignedCell across = shifted(cell, directions.at(edge));
        hidden.at(edge) = own_id > 0 && scene.filled(across) && !scene.filled(shifted(across, kind.neighbour)) &&
                          scene.piece_id(across) == own_id;
    }
    return hidden;
}

Rgb shaded(Rgb colour, double shade) {
    const auto scale = [shade](std::uint8_t channel) {
        return static_cast<std::uint8_t>(std::clamp(static_cast<double>(channel) * shade, 0.0, MAX_CHANNEL));
    };
    return {.red = scale(colour.red), .green = scale(colour.green), .blue = scale(colour.blue)};
}

struct FaceContext {
    const SceneQuery* scene;
    const Camera* camera;
    const ScreenFrame* frame;
    double pixels_per_stud;
    bool has_piece_ids;
};

VisibleFace make_face(const FaceContext& context, const SignedCell& cell, const FaceKind& kind) {
    VisibleFace face;
    for (std::size_t corner = 0; corner < FACE_CORNERS; ++corner) {
        const auto& offset = kind.corners.at(corner);
        const Vec3 point = scaled({
            .x = static_cast<double>(cell.x + offset.at(0)),
            .y = static_cast<double>(cell.y + offset.at(1)),
            .z = static_cast<double>(cell.z + offset.at(2)),
        });
        face.corners.at(corner) =
            pixel_position_of((dot(point, context.camera->right) * context.pixels_per_stud) + context.frame->origin_x,
                              (-dot(point, context.camera->up) * context.pixels_per_stud) + context.frame->origin_y);
    }
    face.fill = shaded(context.scene->colour(cell), kind.shade);
    const Vec3 middle = scaled({
        .x = static_cast<double>(cell.x) + HALF_CELL,
        .y = static_cast<double>(cell.y) + HALF_CELL,
        .z = static_cast<double>(cell.z) + HALF_CELL,
    });
    face.depth = dot(middle, context.camera->forward);
    if (context.has_piece_ids) {
        face.hidden_edge = hidden_edges(*context.scene, cell, kind, edge_directions(kind));
    }
    return face;
}

/// The faces of one kind in one column of the turned scene, from the bottom up.
void collect_column_faces(const FaceContext& context, const FaceKind& kind, std::size_t x, std::size_t y,
                          std::vector<VisibleFace>& faces) {
    for (std::size_t z = 0; z < context.scene->size().at(2); ++z) {
        const SignedCell cell{.x = static_cast<long>(x), .y = static_cast<long>(y), .z = static_cast<long>(z)};
        if (context.scene->filled(cell) && !context.scene->filled(shifted(cell, kind.neighbour))) {
            faces.push_back(make_face(context, cell, kind));
        }
    }
}

std::vector<VisibleFace> collect_faces(const FaceContext& context) {
    std::vector<VisibleFace> faces;
    const std::array<std::size_t, 3> size = context.scene->size();
    for (const FaceKind& kind : FACE_KINDS) {
        for (std::size_t column = 0; column < size.at(0) * size.at(1); ++column) {
            collect_column_faces(context, kind, column / size.at(1), column % size.at(1), faces);
        }
    }
    return faces;
}

void outline_face(RgbImage& image, const VisibleFace& face, Rgb outline) {
    for (std::size_t edge = 0; edge < FACE_CORNERS; ++edge) {
        if (!face.hidden_edge.at(edge)) {
            draw_line(image, face.corners.at(edge), face.corners.at((edge + 1) % FACE_CORNERS), outline, 1);
        }
    }
}

/// Python's `_paint_faces`: far to near; outlines only from MIN_ISO_OUTLINE_PIXELS pixels per stud, and with piece ids
/// only on the edges between different pieces.
void paint_faces(RgbImage& image, std::vector<VisibleFace>& faces, const IsoView& iso) {
    std::ranges::stable_sort(
        faces, [](const VisibleFace& left, const VisibleFace& right) { return -left.depth < -right.depth; });
    const bool outlined = iso.pixels_per_stud >= MIN_ISO_OUTLINE_PIXELS && iso.outline.has_value();
    for (const VisibleFace& face : faces) {
        fill_polygon(image, face.corners, face.fill);
        if (outlined) {
            outline_face(image, face, *iso.outline);
        }
    }
}

void check_scene(const VoxelScene& scene, const IsoView& iso) {
    const GridShape& shape = scene.filled.shape();
    if (iso.view < 0 || iso.view >= ISO_VIEW_COUNT) {
        throw Error("an isometric view is 0, 1, 2 or 3");
    }
    if (scene.colours.size() != scene.filled.values().size()) {
        throw Error("an isometric scene needs one colour per cell");
    }
    if (scene.piece_ids && !(scene.piece_ids->shape() == shape)) {
        throw Error("the piece ids of an isometric scene must have the size of its grid");
    }
}

}  // namespace

GroundVector iso_camera_side(int view) {
    switch (view) {
        case 0:
            return {.x = 1, .y = -1};
        case 1:
            return {.x = 1, .y = 1};
        case 2:
            return {.x = -1, .y = 1};
        case 3:
            return {.x = -1, .y = -1};
        default:
            throw Error("an isometric view is 0, 1, 2 or 3");
    }
}

RgbImage iso_render(const VoxelScene& scene, const IsoView& iso, const Font& font) {
    check_scene(scene, iso);
    const int turns = (3 - iso.view) % ISO_VIEW_COUNT;
    const SceneQuery query(scene, turns);
    const TurnedScene frame_turn(iso.frame_shape ? *iso.frame_shape : scene.filled.shape(), turns);
    const Camera camera = camera_at(iso.elevation_degrees);
    const ScreenFrame frame = screen_frame(frame_turn.size(), camera, iso);
    RgbImage image(std::max(frame.width_pixels, 1), std::max(frame.height_pixels, 1), iso.background);
    const FaceContext context{
        .scene = &query,
        .camera = &camera,
        .frame = &frame,
        .pixels_per_stud = static_cast<double>(iso.pixels_per_stud),
        .has_piece_ids = scene.piece_ids.has_value(),
    };
    std::vector<VisibleFace> faces = collect_faces(context);
    paint_faces(image, faces, iso);
    if (iso.title) {
        font.draw(image, {.x = ISO_MARGIN_PIXELS, .y = ISO_TITLE_TOP}, *iso.title, BLACK_TEXT, ISO_TITLE_TEXT_SIZE);
    }
    return image;
}

RgbImage side_by_side(std::span<const RgbImage> images, Rgb background) {
    if (images.empty()) {
        throw Error("side_by_side needs at least one picture");
    }
    int width = 0;
    int height = 0;
    for (const RgbImage& image : images) {
        width += image.width();
        height = std::max(height, image.height());
    }
    RgbImage combined(width, height, background);
    int left = 0;
    for (const RgbImage& image : images) {
        combined.paste(image, {.x = left, .y = 0});
        left += image.width();
    }
    return combined;
}

RgbImage grid_2x2(std::span<const RgbImage> images, Rgb background) {
    if (images.empty()) {
        throw Error("grid_2x2 needs at least one picture");
    }
    constexpr std::size_t CELLS_PER_ROW = 2;
    constexpr std::size_t MAX_IMAGES = 4;
    int cell_width = 0;
    int cell_height = 0;
    for (const RgbImage& image : images) {
        cell_width = std::max(cell_width, image.width());
        cell_height = std::max(cell_height, image.height());
    }
    RgbImage combined(static_cast<int>(CELLS_PER_ROW) * cell_width, static_cast<int>(CELLS_PER_ROW) * cell_height,
                      background);
    std::size_t index = 0;
    for (const RgbImage& image : images.first(std::min(images.size(), MAX_IMAGES))) {
        combined.paste(image, {
                                  .x = static_cast<int>(index % CELLS_PER_ROW) * cell_width,
                                  .y = static_cast<int>(index / CELLS_PER_ROW) * cell_height,
                              });
        ++index;
    }
    return combined;
}

}  // namespace itb::instructions
