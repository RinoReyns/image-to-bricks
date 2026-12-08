#ifndef ITB_NUMERIC_RANDOM_LEGACY_RANDOM_STATE_HPP
#define ITB_NUMERIC_RANDOM_LEGACY_RANDOM_STATE_HPP

/// @file
/// numpy's legacy `np.random.RandomState` with an integer seed (the wave phases of the base zones, `base/stand.py`),
/// as numpy 2.2.6 draws it (PLAN.md 4.3, 4.5).

#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

namespace itb::numeric {

/// The two ends of numpy's `uniform(low, high)`.
struct UniformBounds {
    double low{0.0};   ///< the value for a draw of 0
    double high{1.0};  ///< the value approached as the draw goes to 1; may be below low
};

/// `np.random.RandomState(seed)`: MT19937 seeded the way numpy seeds an integer (`mt19937_seed`, the same as the
/// constructor of std::mt19937), and the draws the package uses.
class LegacyRandomState {
public:
    /// `np.random.RandomState(seed)`.
    /// @param seed numpy accepts 0 .. 2^32 - 1 (and raises ValueError outside); a caller checks a wider value first.
    explicit LegacyRandomState(std::uint32_t seed);

    /// `uniform(low, high, count)`: low + (high - low) * x for each next double x (random_double_53bit), in order.
    /// Each call goes on from where the last one stopped.
    /// @param bounds low and high.
    /// @param count number of draws (two outputs of the generator each).
    /// @return the draws in the order numpy returns them.
    /// @throws itb::Error when high - low is not finite (numpy raises OverflowError); nothing is drawn then.
    [[nodiscard]] std::vector<double> uniform(UniformBounds bounds, std::size_t count);

private:
    std::mt19937 engine_;
};

}  // namespace itb::numeric

#endif  // ITB_NUMERIC_RANDOM_LEGACY_RANDOM_STATE_HPP
