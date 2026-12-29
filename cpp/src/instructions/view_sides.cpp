#include "itb/instructions/view_sides.hpp"

#include <format>
#include <optional>
#include <string>
#include <string_view>

#include "itb/core/error.hpp"

namespace itb::instructions {

namespace {

GroundVector facing_vector(std::string_view front) {
    if (front == "-y") {
        return {.x = 0, .y = -1};
    }
    if (front == "+y") {
        return {.x = 0, .y = 1};
    }
    if (front == "-x") {
        return {.x = -1, .y = 0};
    }
    if (front == "+x") {
        return {.x = 1, .y = 0};
    }
    throw Error(std::format("--front must be -y, +y, -x or +x, not '{}'", front));
}

GroundVector negated(GroundVector vector) {
    return {.x = -vector.x, .y = -vector.y};
}

int dot(GroundVector left, GroundVector right) {
    return (left.x * right.x) + (left.y * right.y);
}

}  // namespace

std::string_view side_name(FigureSide side) {
    switch (side) {
        case FigureSide::FRONT:
            return "front";
        case FigureSide::BACK:
            return "back";
        case FigureSide::LEFT:
            return "left";
        case FigureSide::RIGHT:
            return "right";
    }
    throw Error("unknown figure side");
}

std::string_view front_or_default(std::optional<std::string_view> front) {
    if (front && (*front == "-y" || *front == "+y" || *front == "-x" || *front == "+x")) {
        return *front;
    }
    return DEFAULT_FRONT;
}

GroundVector figure_left_vector(std::string_view front) {
    const GroundVector facing = facing_vector(front);
    return {.x = -facing.y, .y = facing.x};
}

GroundVector side_vector(FigureSide side, std::string_view front) {
    const GroundVector facing = facing_vector(front);
    const GroundVector left = figure_left_vector(front);
    switch (side) {
        case FigureSide::FRONT:
            return facing;
        case FigureSide::BACK:
            return negated(facing);
        case FigureSide::LEFT:
            return left;
        case FigureSide::RIGHT:
            return negated(left);
    }
    throw Error("unknown figure side");
}

GroundVector screen_right_vector(GroundVector camera_side) {
    return {.x = -camera_side.y, .y = camera_side.x};
}

std::string diagonal_view_name(GroundVector camera_side, std::string_view front) {
    const int along_front = dot(camera_side, facing_vector(front));
    const int along_left = dot(camera_side, figure_left_vector(front));
    return std::format("{}-{}", along_front > 0 ? "front" : "rear", along_left > 0 ? "left" : "right");
}

}  // namespace itb::instructions
