#include "itb/colours/palette_lab.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>
#include <vector>

#include "itb/core/consts.hpp"
#include "itb/core/error.hpp"
#include "itb/numeric/colour/opencv_lab.hpp"

// palette_matching.py: `rgb_to_lab` (float32 RGB / 255.0, then cv2.cvtColor RGB2LAB), `ciede2000` and
// `nearest_lego_color`. numpy 2.2.6 keeps float32 through every step: Python constants are cast to float32 (NEP 50),
// `degrees` / `radians` multiply by 180f / pi_f and pi_f / 180f (npy_math_internal.h.src), `%` is npy_divmodf, `** 2`
// is a square and `** 7` a float32 power.
namespace itb::colours {

namespace {

using numeric::LabFloat;

/// The largest value of an 8-bit channel: `rgb_to_lab` divides by it.
constexpr float CHANNEL_MAX = 255.0F;

/// 25 ** 7, a Python float, cast to float32 where it meets a float32 array.
constexpr auto TWENTY_FIVE_POW_7 = static_cast<float>(6103515625.0);

constexpr float HALF_TURN_DEGREES = 180.0F;
constexpr float FULL_TURN_DEGREES = 360.0F;

/// RAD2DEG and DEG2RAD of numpy's float32 math: the quotient of the float32 constants.
constexpr float PI_FLOAT = std::numbers::pi_v<float>;
constexpr float RADIANS_TO_DEGREES = HALF_TURN_DEGREES / PI_FLOAT;
constexpr float DEGREES_TO_RADIANS = PI_FLOAT / HALF_TURN_DEGREES;

/// The CIEDE2000 weights, as palette_matching.py writes them (float32 after the cast).
constexpr float CHROMA_POWER = 7.0F;
constexpr float HUE_WEIGHT_1 = 0.17F;
constexpr float HUE_WEIGHT_2 = 0.24F;
constexpr float HUE_WEIGHT_3 = 0.32F;
constexpr float HUE_WEIGHT_4 = 0.20F;
constexpr float HUE_OFFSET_1_DEGREES = 30.0F;
constexpr float HUE_OFFSET_3_DEGREES = 6.0F;
constexpr float HUE_OFFSET_4_DEGREES = 63.0F;
constexpr float ROTATION_PEAK_DEGREES = 30.0F;
constexpr float ROTATION_CENTRE_DEGREES = 275.0F;
constexpr float ROTATION_WIDTH_DEGREES = 25.0F;
constexpr float LIGHTNESS_MIDDLE = 50.0F;
constexpr float LIGHTNESS_SCALE_WEIGHT = 0.015F;
constexpr float LIGHTNESS_SCALE_OFFSET = 20.0F;
constexpr float CHROMA_SCALE_WEIGHT = 0.045F;
constexpr float HUE_SCALE_WEIGHT = 0.015F;
/// The 2 of CIEDE2000's halves, means of two values and doubled terms.
constexpr float TWO = 2.0F;
/// The hue multiples of T's third and fourth cosines.
constexpr float HUE_MULTIPLE_3 = 3.0F;
constexpr float HUE_MULTIPLE_4 = 4.0F;

/// The chroma terms of both colours after the a* correction (C' and h' of CIEDE2000).
/// The means of both colours that R_T reads.
struct ChromaHueMeans {
    float hue_degrees;  ///< H'
    float chroma;       ///< the mean of C'1 and C'2
};

struct PrimedChroma {
    float chroma_1;       ///< C'1
    float chroma_2;       ///< C'2
    float hue_1_degrees;  ///< h'1, 0 .. 360
    float hue_2_degrees;  ///< h'2, 0 .. 360
};

float degrees(float radians) {
    return radians * RADIANS_TO_DEGREES;
}

float radians(float degrees) {
    return degrees * DEGREES_TO_RADIANS;
}

float square(float value) {
    return value * value;
}

/// `value % 360` of a float32 (npy_divmodf with a positive divisor).
float modulo_full_turn(float value) {
    const float remainder = std::fmod(value, FULL_TURN_DEGREES);
    if (remainder == 0.0F) {
        return 0.0F;
    }
    return remainder < 0.0F ? remainder + FULL_TURN_DEGREES : remainder;
}

/// sqrt(C^7 / (C^7 + 25^7)): the chroma factor of G and of R_C.
float chroma_factor(float chroma_mean) {
    const float chroma_pow_7 = std::pow(chroma_mean, CHROMA_POWER);
    return std::sqrt(chroma_pow_7 / (chroma_pow_7 + TWENTY_FIVE_POW_7));
}

PrimedChroma prime_chroma(const LabFloat& first, const LabFloat& second) {
    const float chroma_mean =
        (std::hypot(first.green_red, first.blue_yellow) + std::hypot(second.green_red, second.blue_yellow)) / TWO;
    const float compensation = 0.5F * (1.0F - chroma_factor(chroma_mean));
    const float a_1 = first.green_red * (1.0F + compensation);
    const float a_2 = second.green_red * (1.0F + compensation);
    return {
        .chroma_1 = std::hypot(a_1, first.blue_yellow),
        .chroma_2 = std::hypot(a_2, second.blue_yellow),
        .hue_1_degrees = modulo_full_turn(degrees(std::atan2(first.blue_yellow, a_1))),
        .hue_2_degrees = modulo_full_turn(degrees(std::atan2(second.blue_yellow, a_2))),
    };
}

/// Delta H' (the hue difference as a distance).
float hue_distance(const PrimedChroma& primed) {
    const float product = primed.chroma_1 * primed.chroma_2;
    float hue_difference = primed.hue_2_degrees - primed.hue_1_degrees;
    if (hue_difference > HALF_TURN_DEGREES) {
        hue_difference -= FULL_TURN_DEGREES;
    } else if (hue_difference < -HALF_TURN_DEGREES) {
        hue_difference += FULL_TURN_DEGREES;
    }
    if (product == 0.0F) {
        hue_difference = 0.0F;
    }
    return TWO * std::sqrt(product) * std::sin(radians(hue_difference / TWO));
}

/// The mean hue H' in degrees.
float hue_mean_degrees(const PrimedChroma& primed) {
    const float hue_sum = primed.hue_1_degrees + primed.hue_2_degrees;
    if (primed.chroma_1 * primed.chroma_2 == 0.0F) {
        return hue_sum;
    }
    if (std::abs(primed.hue_1_degrees - primed.hue_2_degrees) > HALF_TURN_DEGREES) {
        return (hue_sum < FULL_TURN_DEGREES ? hue_sum + FULL_TURN_DEGREES : hue_sum - FULL_TURN_DEGREES) / TWO;
    }
    return hue_sum / TWO;
}

/// T: the hue weighting of S_H.
float hue_weight(float hue_mean) {
    return 1.0F - (HUE_WEIGHT_1 * std::cos(radians(hue_mean - HUE_OFFSET_1_DEGREES))) +
           (HUE_WEIGHT_2 * std::cos(radians(TWO * hue_mean))) +
           (HUE_WEIGHT_3 * std::cos(radians((HUE_MULTIPLE_3 * hue_mean) + HUE_OFFSET_3_DEGREES))) -
           (HUE_WEIGHT_4 * std::cos(radians((HUE_MULTIPLE_4 * hue_mean) - HUE_OFFSET_4_DEGREES)));
}

/// R_T: the rotation term that couples the chroma and hue differences.
float rotation_term(const ChromaHueMeans& means) {
    const float rotation_degrees =
        ROTATION_PEAK_DEGREES *
        std::exp(-square((means.hue_degrees - ROTATION_CENTRE_DEGREES) / ROTATION_WIDTH_DEGREES));
    return -std::sin(radians(TWO * rotation_degrees)) * (TWO * chroma_factor(means.chroma));
}

/// S_L: the lightness scale.
float lightness_scale(float lightness_mean) {
    const float offset_squared = square(lightness_mean - LIGHTNESS_MIDDLE);
    return 1.0F + (LIGHTNESS_SCALE_WEIGHT * offset_squared / std::sqrt(LIGHTNESS_SCALE_OFFSET + offset_squared));
}

}  // namespace

float ciede2000(const LabFloat& first, const LabFloat& second) {
    const PrimedChroma primed = prime_chroma(first, second);
    const float chroma_mean = (primed.chroma_1 + primed.chroma_2) / TWO;
    const float hue_mean = hue_mean_degrees(primed);
    const float lightness_term =
        (second.lightness - first.lightness) / lightness_scale((first.lightness + second.lightness) / TWO);
    const float chroma_term = (primed.chroma_2 - primed.chroma_1) / (1.0F + (CHROMA_SCALE_WEIGHT * chroma_mean));
    const float hue_term = hue_distance(primed) / (1.0F + (HUE_SCALE_WEIGHT * chroma_mean * hue_weight(hue_mean)));
    return std::sqrt(square(lightness_term) + square(chroma_term) + square(hue_term) +
                     (rotation_term({.hue_degrees = hue_mean, .chroma = chroma_mean}) * chroma_term * hue_term));
}

PaletteMatcher::PaletteMatcher() {
    palette_.reserve(PALETTE.size());
    for (const PaletteColour& colour : PALETTE) {
        const RgbValues rgb{
            static_cast<float>(colour.rgb.red),
            static_cast<float>(colour.rgb.green),
            static_cast<float>(colour.rgb.blue),
        };
        palette_.push_back({.id = colour.id, .lab = rgb_to_lab(rgb)});
    }
}

numeric::LabFloat PaletteMatcher::rgb_to_lab(const RgbValues& rgb) const {
    return converter_.rgb_to_lab({
        .red = rgb.at(0) / CHANNEL_MAX,
        .green = rgb.at(1) / CHANNEL_MAX,
        .blue = rgb.at(2) / CHANNEL_MAX,
    });
}

int PaletteMatcher::nearest_colour_id(const RgbValues& rgb, std::span<const int> allowed) const {
    const LabFloat lab = rgb_to_lab(rgb);
    const PaletteLab* nearest = nullptr;
    float nearest_distance = 0.0F;
    for (const PaletteLab& colour : palette_) {
        if (!allowed.empty() && std::ranges::find(allowed, colour.id) == allowed.end()) {
            continue;
        }
        const float distance = ciede2000(lab, colour.lab);
        if (nearest == nullptr || distance < nearest_distance) {
            nearest = &colour;
            nearest_distance = distance;
        }
    }
    if (nearest == nullptr) {
        throw Error("nearest_lego_color: no palette colour is allowed");
    }
    return nearest->id;
}

const numeric::OpenCvLabConverter& PaletteMatcher::converter() const {
    return converter_;
}

}  // namespace itb::colours
