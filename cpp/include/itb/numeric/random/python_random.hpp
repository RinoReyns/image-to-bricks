#ifndef ITB_NUMERIC_RANDOM_PYTHON_RANDOM_HPP
#define ITB_NUMERIC_RANDOM_PYTHON_RANDOM_HPP

/// @file
/// CPython's `random.Random` with an integer seed (the random tilings of the joint re-tiling,
/// `packing/joint_retile.py`), as CPython 3.12 draws it (PLAN.md 4.3, 4.5).

#include <cstddef>
#include <cstdint>
#include <random>
#include <span>

namespace itb::numeric {

/// `random.Random(seed)`: MT19937 seeded the way CPython seeds an integer (`init_by_array` of its 32-bit words, which
/// std::seed_seq does not do), and the draws the package uses.
class PythonRandom {
public:
    /// `random.Random(seed)` for an integer seed of at most 64 bits.
    /// @param seed_magnitude the absolute value of the seed (CPython uses abs(seed), so 7 and -7 give the same draws).
    explicit PythonRandom(std::uint64_t seed_magnitude);

    /// `random()`.
    /// @return the next double in [0, 1) (random_double_53bit).
    [[nodiscard]] double random();

    /// `choices(population, weights=weights)[0]`, as an index into the population: the weights are summed left to
    /// right into cumulative weights, then the first index whose cumulative weight is above random() * total, among
    /// all but the last (`bisect_right(cumulative, random() * total, 0, n - 1)`). Always one random() per call, also
    /// for a single weight.
    /// @param weights one weight per member of the population, in its order.
    /// @return the index of the chosen member.
    /// @throws itb::Error where CPython raises: no weights, a total of at most 0, or a total that is not finite;
    /// nothing is drawn then.
    [[nodiscard]] std::size_t choices(std::span<const double> weights);

private:
    std::mt19937 engine_;
};

}  // namespace itb::numeric

#endif  // ITB_NUMERIC_RANDOM_PYTHON_RANDOM_HPP
