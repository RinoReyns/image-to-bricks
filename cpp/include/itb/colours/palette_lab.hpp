#ifndef ITB_COLOURS_PALETTE_LAB_HPP
#define ITB_COLOURS_PALETTE_LAB_HPP

/// @file
/// RGB -> CIE Lab -> nearest palette colour by CIEDE2000 (`rgb_to_lab`, `ciede2000`, `nearest_lego_color` of
/// image_to_bricks/colours/palette_matching.py). Python runs CIEDE2000 in float32 with numpy's float32 sine, cosine,
/// arc tangent, exponential, power and hypot, whose last bit depends on the platform; the port runs the same float32
/// steps in the same order with the C++ float functions (DEVIATIONS.md D4).

#include <array>
#include <span>
#include <vector>

#include "itb/numeric/colour/opencv_lab.hpp"

namespace itb::colours {

/// An RGB colour as float32 values 0 .. 255 (a sampled colour, a median, a region mean).
using RgbValues = std::array<float, 3>;

/// Python's `ciede2000(lab1, lab2)` of one pair with lightness_factor 1 (the only factor the package passes).
/// @param first L*, a*, b* of the first colour.
/// @param second L*, a*, b* of the second colour.
/// @return the CIEDE2000 colour difference in float32.
[[nodiscard]] float ciede2000(const numeric::LabFloat& first, const numeric::LabFloat& second);

/// One palette colour with its Lab value, as `_PAL_IDS` / `_PAL_LAB` hold it.
struct PaletteLab {
    int id{0};                ///< palette id
    numeric::LabFloat lab{};  ///< `rgb_to_lab` of the palette RGB
};

/// The palette in Lab and the Lab converter: `rgb_to_lab` and `nearest_lego_color`.
class PaletteMatcher {
public:
    /// Builds OpenCV's Lab table and the Lab value of every palette colour.
    PaletteMatcher();

    /// Python's `rgb_to_lab` of one colour: float32 RGB / 255, then OpenCV's float RGB -> Lab.
    /// @param rgb red, green, blue, 0 .. 255.
    /// @return L*, a*, b*.
    [[nodiscard]] numeric::LabFloat rgb_to_lab(const RgbValues& rgb) const;

    /// Python's `nearest_lego_color(rgb, allowed)`: the palette colour of smallest CIEDE2000 difference, the first in
    /// palette order of equal ones.
    /// @param rgb red, green, blue, 0 .. 255.
    /// @param allowed palette ids to choose from; empty = the whole palette.
    /// @return the palette id.
    /// @throws itb::Error when no palette colour is allowed (numpy's argmin of an empty row raises ValueError).
    [[nodiscard]] int nearest_colour_id(const RgbValues& rgb, std::span<const int> allowed) const;

    /// The OpenCV Lab converter the matcher uses (also for Lab -> RGB).
    /// @return the converter.
    [[nodiscard]] const numeric::OpenCvLabConverter& converter() const;

private:
    numeric::OpenCvLabConverter converter_;
    std::vector<PaletteLab> palette_;
};

}  // namespace itb::colours

#endif  // ITB_COLOURS_PALETTE_LAB_HPP
