#include "itb/instructions/view_sides.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <string_view>
#include <vector>

#include "itb/core/error.hpp"

namespace {

using itb::instructions::FigureSide;
using itb::instructions::GroundVector;

struct SideCase {
    std::string_view front;
    FigureSide side;
    GroundVector direction;
};

// Python: side_vector(side, front) for every front and every side.
TEST(SideVector, EverySideOfTheFigureForEveryFront) {
    const std::vector<SideCase> cases{
        {.front = "-y", .side = FigureSide::FRONT, .direction = {.x = 0, .y = -1}},
        {.front = "-y", .side = FigureSide::BACK, .direction = {.x = 0, .y = 1}},
        {.front = "-y", .side = FigureSide::LEFT, .direction = {.x = 1, .y = 0}},
        {.front = "-y", .side = FigureSide::RIGHT, .direction = {.x = -1, .y = 0}},
        {.front = "+y", .side = FigureSide::FRONT, .direction = {.x = 0, .y = 1}},
        {.front = "+y", .side = FigureSide::BACK, .direction = {.x = 0, .y = -1}},
        {.front = "+y", .side = FigureSide::LEFT, .direction = {.x = -1, .y = 0}},
        {.front = "+y", .side = FigureSide::RIGHT, .direction = {.x = 1, .y = 0}},
        {.front = "-x", .side = FigureSide::FRONT, .direction = {.x = -1, .y = 0}},
        {.front = "-x", .side = FigureSide::BACK, .direction = {.x = 1, .y = 0}},
        {.front = "-x", .side = FigureSide::LEFT, .direction = {.x = 0, .y = -1}},
        {.front = "-x", .side = FigureSide::RIGHT, .direction = {.x = 0, .y = 1}},
        {.front = "+x", .side = FigureSide::FRONT, .direction = {.x = 1, .y = 0}},
        {.front = "+x", .side = FigureSide::BACK, .direction = {.x = -1, .y = 0}},
        {.front = "+x", .side = FigureSide::LEFT, .direction = {.x = 0, .y = 1}},
        {.front = "+x", .side = FigureSide::RIGHT, .direction = {.x = 0, .y = -1}},
    };
    for (const SideCase& side_case : cases) {
        EXPECT_EQ(itb::instructions::side_vector(side_case.side, side_case.front), side_case.direction)
            << side_case.front << " " << itb::instructions::side_name(side_case.side);
    }
}

struct LeftCase {
    std::string_view front;
    GroundVector left;
};

TEST(FigureLeftVector, IsTheUpAxisCrossTheFacingDirection) {
    const std::vector<LeftCase> cases{
        {.front = "-y", .left = {.x = 1, .y = 0}},
        {.front = "+y", .left = {.x = -1, .y = 0}},
        {.front = "-x", .left = {.x = 0, .y = -1}},
        {.front = "+x", .left = {.x = 0, .y = 1}},
    };
    for (const LeftCase& left_case : cases) {
        EXPECT_EQ(itb::instructions::figure_left_vector(left_case.front), left_case.left) << left_case.front;
    }
}

struct RightCase {
    GroundVector camera_side;
    GroundVector right;
};

TEST(ScreenRightVector, PointsToTheRightOfThePictureForTheCamera) {
    const std::vector<RightCase> cases{
        {.camera_side = {.x = 0, .y = -1}, .right = {.x = 1, .y = 0}},
        {.camera_side = {.x = 0, .y = 1}, .right = {.x = -1, .y = 0}},
        {.camera_side = {.x = 1, .y = 0}, .right = {.x = 0, .y = 1}},
        {.camera_side = {.x = -1, .y = 0}, .right = {.x = 0, .y = -1}},
    };
    for (const RightCase& right_case : cases) {
        EXPECT_EQ(itb::instructions::screen_right_vector(right_case.camera_side), right_case.right);
    }
}

struct DiagonalCase {
    GroundVector camera_side;
    std::string_view front;
    std::string_view name;
};

TEST(DiagonalViewName, NamesTheCameraByTheFiguresOwnSides) {
    const std::vector<DiagonalCase> cases{
        {.camera_side = {.x = 1, .y = -1}, .front = "-y", .name = "front-left"},
        {.camera_side = {.x = 1, .y = 1}, .front = "-y", .name = "rear-left"},
        {.camera_side = {.x = -1, .y = 1}, .front = "-y", .name = "rear-right"},
        {.camera_side = {.x = -1, .y = -1}, .front = "-y", .name = "front-right"},
        {.camera_side = {.x = 1, .y = -1}, .front = "+x", .name = "front-right"},
        {.camera_side = {.x = 1, .y = 1}, .front = "+x", .name = "front-left"},
        {.camera_side = {.x = -1, .y = 1}, .front = "+x", .name = "rear-left"},
        {.camera_side = {.x = -1, .y = -1}, .front = "+x", .name = "rear-right"},
    };
    for (const DiagonalCase& diagonal : cases) {
        EXPECT_EQ(itb::instructions::diagonal_view_name(diagonal.camera_side, diagonal.front), diagonal.name)
            << diagonal.front;
    }
}

TEST(FrontOrDefault, KeepsAValidFrontAndFallsBackToMinusY) {
    EXPECT_EQ(itb::instructions::front_or_default("+x"), "+x");
    EXPECT_EQ(itb::instructions::front_or_default(std::nullopt), "-y");
    EXPECT_EQ(itb::instructions::front_or_default("up"), "-y");
}

TEST(SideVector, AnUnknownFrontIsAnError) {
    EXPECT_THROW(static_cast<void>(itb::instructions::side_vector(FigureSide::FRONT, "up")), itb::Error);
    EXPECT_THROW(static_cast<void>(itb::instructions::figure_left_vector("")), itb::Error);
}

}  // namespace
