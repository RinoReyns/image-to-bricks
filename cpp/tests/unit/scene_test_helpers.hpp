#ifndef ITB_TESTS_UNIT_SCENE_TEST_HELPERS_HPP
#define ITB_TESTS_UNIT_SCENE_TEST_HELPERS_HPP

/// @file
/// What the tests of the step pictures compare: the colours and piece numbers of the filled cells of a scene (the
/// others are never drawn) and the file names and sizes of pictures.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "itb/instructions/iso_render.hpp"
#include "itb/instructions/rgb_image.hpp"
#include "itb/instructions/step_pictures.hpp"

namespace itb::tests {

/// @return the colours of the filled cells, in the order of the grid
inline std::vector<instructions::Rgb> filled_colours(const instructions::VoxelScene& scene) {
    std::vector<instructions::Rgb> colours;
    const auto cells = scene.filled.values();
    for (std::size_t offset = 0; offset < cells.size(); ++offset) {
        if (cells.subspan(offset, 1).front() != 0) {
            colours.push_back(scene.colours.at(offset));
        }
    }
    return colours;
}

/// @return the piece numbers of the filled cells, in the order of the grid; none without numbers
inline std::vector<std::int32_t> filled_numbers(const instructions::VoxelScene& scene) {
    std::vector<std::int32_t> numbers;
    if (!scene.piece_ids) {
        return numbers;
    }
    const auto cells = scene.filled.values();
    for (std::size_t offset = 0; offset < cells.size(); ++offset) {
        if (cells.subspan(offset, 1).front() != 0) {
            numbers.push_back(scene.piece_ids->values().subspan(offset, 1).front());
        }
    }
    return numbers;
}

/// @return "<file> <width> <height>" of every picture
inline std::vector<std::string> names_and_sizes(const std::vector<instructions::NamedPicture>& pictures) {
    std::vector<std::string> lines;
    lines.reserve(pictures.size());
    for (const instructions::NamedPicture& picture : pictures) {
        lines.push_back(picture.path.generic_string() + " " + std::to_string(picture.image.width()) + " " +
                        std::to_string(picture.image.height()));
    }
    return lines;
}

}  // namespace itb::tests

#endif  // ITB_TESTS_UNIT_SCENE_TEST_HELPERS_HPP
