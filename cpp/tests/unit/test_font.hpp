#ifndef ITB_TESTS_TEST_FONT_HPP
#define ITB_TESTS_TEST_FONT_HPP

/// @file
/// The font of the picture tests: DejaVu Sans from the program's own font folder (`ITB_FONT_DIR`).

#include <filesystem>

#include "itb/instructions/text.hpp"

namespace itb::tests {

/// @return DejaVu Sans, read once
inline const instructions::Font& dejavu_sans() {
    static const instructions::Font DEJAVU_SANS =
        instructions::Font::from_file(std::filesystem::path(ITB_FONT_DIR) / "DejaVuSans.ttf");
    return DEJAVU_SANS;
}

}  // namespace itb::tests

#endif  // ITB_TESTS_TEST_FONT_HPP
