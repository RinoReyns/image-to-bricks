#include "itb/instructions/rgb_image.hpp"

#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <span>

#include "itb/core/error.hpp"

namespace itb::instructions {
namespace {

constexpr std::size_t CHANNEL_COUNT = 3;
constexpr unsigned MAX_COVERAGE = 255;
constexpr unsigned HALF_COVERAGE = 127;
constexpr std::size_t MAX_PIXEL_COUNT = 268435456;  // 2^28, far above any instruction picture; stops a size typo

/// One channel of a blend.
/// @param below the value under the colour
/// @param above the value of the colour laid over it
/// @param coverage 0..255, how much of `above` shows
/// @return the mix, rounded to nearest
std::uint8_t blend_channel(std::uint8_t below, std::uint8_t above, std::uint8_t coverage) {
    const unsigned mixed = (below * (MAX_COVERAGE - coverage)) + (above * static_cast<unsigned>(coverage));
    return static_cast<std::uint8_t>((mixed + HALF_COVERAGE) / MAX_COVERAGE);
}

}  // namespace

PixelPosition pixel_position_of(double x, double y) {
    return {.x = static_cast<int>(x), .y = static_cast<int>(y)};
}

RgbImage::RgbImage(int width_pixels, int height_pixels, Rgb background) : width_(width_pixels), height_(height_pixels) {
    if (width_pixels < 1 || height_pixels < 1) {
        throw Error(std::format("a picture needs a width and a height of at least 1 pixel, got {} x {}", width_pixels,
                                height_pixels));
    }
    const std::size_t pixel_count = static_cast<std::size_t>(width_pixels) * static_cast<std::size_t>(height_pixels);
    if (pixel_count > MAX_PIXEL_COUNT) {
        throw Error(std::format("a picture of {} x {} pixels is too large", width_pixels, height_pixels));
    }
    rgb_.reserve(pixel_count * CHANNEL_COUNT);
    for (std::size_t pixel_index = 0; pixel_index < pixel_count; ++pixel_index) {
        rgb_.insert(rgb_.end(), {background.red, background.green, background.blue});
    }
}

int RgbImage::width() const {
    return width_;
}

int RgbImage::height() const {
    return height_;
}

bool RgbImage::contains(PixelPosition position) const {
    return position.x >= 0 && position.x < width_ && position.y >= 0 && position.y < height_;
}

std::size_t RgbImage::offset_of(PixelPosition position) const {
    const std::size_t row = static_cast<std::size_t>(position.y) * static_cast<std::size_t>(width_);
    return (row + static_cast<std::size_t>(position.x)) * CHANNEL_COUNT;
}

Rgb RgbImage::pixel(PixelPosition position) const {
    if (!contains(position)) {
        throw Error(
            std::format("pixel ({}, {}) lies outside a picture of {} x {}", position.x, position.y, width_, height_));
    }
    const std::size_t offset = offset_of(position);
    return {.red = rgb_.at(offset), .green = rgb_.at(offset + 1), .blue = rgb_.at(offset + 2)};
}

void RgbImage::set_pixel(PixelPosition position, Rgb colour) {
    blend_pixel(position, colour, std::numeric_limits<std::uint8_t>::max());
}

void RgbImage::blend_pixel(PixelPosition position, Rgb colour, std::uint8_t coverage) {
    if (!contains(position)) {
        return;
    }
    const std::size_t offset = offset_of(position);
    rgb_.at(offset) = blend_channel(rgb_.at(offset), colour.red, coverage);
    rgb_.at(offset + 1) = blend_channel(rgb_.at(offset + 1), colour.green, coverage);
    rgb_.at(offset + 2) = blend_channel(rgb_.at(offset + 2), colour.blue, coverage);
}

void RgbImage::paste(const RgbImage& source, PixelPosition top_left) {
    for (int row = 0; row < source.height(); ++row) {
        for (int column = 0; column < source.width(); ++column) {
            const PixelPosition from{.x = column, .y = row};
            set_pixel({.x = top_left.x + column, .y = top_left.y + row}, source.pixel(from));
        }
    }
}

std::span<const std::uint8_t> RgbImage::bytes() const {
    return rgb_;
}

}  // namespace itb::instructions
