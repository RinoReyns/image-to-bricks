#ifndef ITB_NUMERIC_RANDOM_OPENCV_RNG_HPP
#define ITB_NUMERIC_RANDOM_OPENCV_RNG_HPP

/// @file
/// OpenCV's `cv::RNG` (multiply-with-carry, OpenCV 5.1.0 `core/operations.hpp`): the generator `cv2.kmeans` draws its
/// k-means++ centres from after `cv2.setRNGSeed(seed)` (`colours/palette_matching.py`, PLAN.md 4.5).

#include <cstdint>

namespace itb::numeric {

/// `cv::RNG`: a 64-bit state, each step `state = low32(state) * 4164903690 + high32(state)`.
class OpenCvRng {
public:
    /// `cv::RNG(seed)`, which `cv::setRNGSeed(seed)` assigns to the thread's generator.
    /// @param seed the start state; 0 becomes 0xffffffff, as in OpenCV.
    explicit OpenCvRng(std::uint64_t seed);

    /// `cv::RNG::next()`, also `(unsigned)rng`.
    /// @return the low 32 bits of the new state.
    [[nodiscard]] std::uint32_t next();

    /// `(double)rng`: two draws, the first as the high 32 bits, times 2^-64 (the 64-bit value rounded to double).
    /// @return a double in [0, 1].
    [[nodiscard]] double next_double();

private:
    std::uint64_t state_;
};

}  // namespace itb::numeric

#endif  // ITB_NUMERIC_RANDOM_OPENCV_RNG_HPP
