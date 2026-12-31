#ifndef ITB_TESTS_PARITY_CANONICAL_FINGERPRINT_HPP
#define ITB_TESTS_PARITY_CANONICAL_FINGERPRINT_HPP

/// @file
/// The canonical fingerprint of a build (PLAN.md 4.1, level 3): the sha256 of its piece list in a fixed text format,
/// the same on every platform. cpp/tools/parity/canonical_fingerprint.py computes the same text from a model file and
/// writes the committed `parity_data/golden/<case>.fingerprint.txt`.

#include <string>
#include <vector>

#include "itb/core/model.hpp"

namespace itb::parity {

/// The pieces as text: one line "x y z w d h_plates colour notch" per piece, the lines sorted, each ended by '\n'.
/// @param pieces the pieces, in any order.
/// @return the text.
[[nodiscard]] std::string canonical_piece_text(const std::vector<PlacedBrick>& pieces);

/// The sha256 of canonical_piece_text, in lowercase hex.
/// @param pieces the pieces, in any order.
/// @return the 64 hex digits.
[[nodiscard]] std::string canonical_fingerprint(const std::vector<PlacedBrick>& pieces);

}  // namespace itb::parity

#endif  // ITB_TESTS_PARITY_CANONICAL_FINGERPRINT_HPP
