#ifndef ITB_TESTS_PARITY_GOLDEN_CASES_HPP
#define ITB_TESTS_PARITY_GOLDEN_CASES_HPP

/// @file
/// The names of the public golden cases (`tests/fixtures/public/golden_cases.json`), one folder of `parity_data` each.

#include <array>
#include <string_view>

namespace itb::parity {

/// Every public golden case: three vertex-coloured figures and the textured robot (`make_textured_fixture.py`; recorded
/// without its packing stages, make_stage_fixtures.py `COLOUR_ONLY_CASES`).
inline constexpr auto GOLDEN_CASE_NAMES = std::to_array<std::string_view>({"robot", "frog", "bear", "textured_robot"});

}  // namespace itb::parity

#endif  // ITB_TESTS_PARITY_GOLDEN_CASES_HPP
