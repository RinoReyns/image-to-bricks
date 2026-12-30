#include "itb/instructions/subassembly_pictures.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "itb/analysis/build_order.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/instructions/build_maps.hpp"
#include "itb/instructions/rgb_image.hpp"
#include "scene_test_helpers.hpp"
#include "tail_model.hpp"
#include "test_font.hpp"

namespace {

using itb::LegoModel;
using itb::analysis::Build;
using itb::analysis::SubAssembly;
using itb::instructions::GridRegion;
using itb::instructions::Rgb;
using itb::instructions::StepScene;
using itb::tests::dejavu_sans;
using itb::tests::filled_colours;
using itb::tests::filled_numbers;
using itb::tests::names_and_sizes;
using itb::tests::tail_model;

constexpr Rgb ORANGE{.red = 254, .green = 138, .blue = 24};
constexpr Rgb FADED_ORANGE{.red = 254, .green = 202, .blue = 151};
constexpr GridRegion TAIL_REGION{.x0 = 0, .x1 = 9, .y0 = 0, .y1 = 2};

/// The tail model and its plan: S1 = the tail (big), S1.1 = the nub and its holder (inline).
struct TailPlan {
    LegoModel model;  ///< tail_model()
    Build build;      ///< its plan_build
};

TailPlan tail_plan() {
    LegoModel model = tail_model();
    Build build = itb::analysis::plan_build(model.bricks);
    return {.model = std::move(model), .build = std::move(build)};
}

const SubAssembly& tail_of(const TailPlan& plan) {
    return plan.build.subassemblies.front();
}

const SubAssembly& nub_of(const TailPlan& plan) {
    return tail_of(plan).build.subassemblies.front();
}

std::array<int, 4> numbers_of(const GridRegion& region) {
    return {region.x0, region.x1, region.y0, region.y1};
}

GridRegion tail_footprint(const TailPlan& plan, const itb::instructions::FootprintRoom& room) {
    return itb::instructions::footprint_region(plan.model.bricks, tail_of(plan).build.pieces, plan.model.grid.shape(),
                                               room);
}

// Python: footprint_region(S1.pieces, grid shape, margin, min_span) for (2, 9), (0, 0) and (1, 4): widened evenly,
// shifted back into the grid (6 x 2 x 9).
TEST(FootprintRegion, WidensEvenlyAndStaysInTheGrid) {
    const TailPlan plan = tail_plan();
    EXPECT_EQ(numbers_of(tail_footprint(plan, {.margin_studs = 2, .min_span_studs = 9})), (std::array{0, 9, 0, 2}));
    EXPECT_EQ(numbers_of(tail_footprint(plan, {.margin_studs = 0, .min_span_studs = 0})), (std::array{1, 7, 0, 1}));
    EXPECT_EQ(numbers_of(tail_footprint(plan, {.margin_studs = 1, .min_span_studs = 4})), (std::array{0, 8, 0, 2}));
}

TEST(FootprintRegion, NoPieceIsAnError) {
    const TailPlan plan = tail_plan();
    EXPECT_THROW((void)itb::instructions::footprint_region(plan.model.bricks, {}, plan.model.grid.shape(), {}),
                 itb::Error);
}

// Python: is_inline(S1), is_inline(S1.1), inline_step_labels(plan) == {"S1.1": "3a"}
TEST(InlineStepLabels, ASmallNestedPartIsAPreStepOfItsParentsStep) {
    const TailPlan plan = tail_plan();
    EXPECT_FALSE(itb::instructions::is_inline(tail_of(plan), plan.model.bricks));
    EXPECT_TRUE(itb::instructions::is_inline(nub_of(plan), plan.model.bricks));
    EXPECT_EQ(itb::instructions::inline_step_labels(plan.build, plan.model.bricks),
              (std::map<std::string, std::string>{{"S1.1", "3a"}}));
}

// Python: step_title(S1, 2) (its steps are the layers 1 to 4)
TEST(StepTitle, NamesTheStepAmongTheSubassemblysSteps) {
    const TailPlan plan = tail_plan();
    EXPECT_EQ(itb::instructions::step_title(tail_of(plan), plan.model.bricks, 2), "S1 step 2/4");
    EXPECT_THROW((void)itb::instructions::step_title(tail_of(plan), plan.model.bricks, 5), itb::Error);
}

StepScene tail_step_scene(const TailPlan& plan, int layer) {
    return itb::instructions::subassembly_step_scene(
        plan.model, {.subassembly = &tail_of(plan), .layer = layer, .region = TAIL_REGION});
}

// Python: the arrays _render_step_view(model, S1, 2, (0, 9, 0, 2)) hands iso_render: S1's layers 1 and 2, the nub
// (S1.1, placed on layer 3) left out, layer 1 faded; the frame is all of S1 (layers 1 to 4). Numbers are positions in
// S1's own piece list.
TEST(SubassemblyStepScene, TheNestedPartWaitsForItsStepAndEarlierStepsAreFaded) {
    const StepScene step = tail_step_scene(tail_plan(), 2);
    EXPECT_EQ(step.frame, (itb::GridShape{.layers = 4, .rows = 2, .columns = 9}));
    EXPECT_EQ(filled_numbers(step.scene), (std::vector<std::int32_t>{1, 1, 2, 2, 2}));
    EXPECT_EQ(filled_colours(step.scene), (std::vector<Rgb>{FADED_ORANGE, FADED_ORANGE, ORANGE, ORANGE, ORANGE}));
}

// Python: the same on layer 3, where S1.1 is placed: its nub on layer 2 and its holder appear.
TEST(SubassemblyStepScene, TheNestedPartIsInOnTheStepItIsPlacedOn) {
    const StepScene step = tail_step_scene(tail_plan(), 3);
    EXPECT_EQ(step.scene.filled.shape(), (itb::GridShape{.layers = 3, .rows = 2, .columns = 9}));
    EXPECT_EQ(filled_numbers(step.scene), (std::vector<std::int32_t>{1, 1, 2, 2, 2, 3, 4, 5, 5}));
}

// Python: the files generate_subassembly_images(model, plan, outdir) saves and their sizes: S1 is big (a map and a view
// per step), S1.1 is small (maps only, titled "3a: 1/2").
TEST(SubassemblyPictures, MapsOfEveryStepAndViewsOfTheBigOnes) {
    const TailPlan plan = tail_plan();
    EXPECT_EQ(names_and_sizes(itb::instructions::subassembly_pictures(plan.model, plan.build, true, dejavu_sans())),
              (std::vector<std::string>{"S1_step_01.png 374 236", "S1_view_01.png 128 93", "S1_step_02.png 374 236",
                                        "S1_view_02.png 128 93", "S1_step_03.png 374 266", "S1_view_03.png 128 93",
                                        "S1_step_04.png 374 236", "S1_view_04.png 128 93", "S1.1_step_01.png 374 176",
                                        "S1.1_step_02.png 374 176"}));
}

}  // namespace
