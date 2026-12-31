// The text format of the canonical fingerprint (canonical_fingerprint.hpp): the full build test compares the
// fingerprint of every golden build with its committed file, so the format must not depend on the order of the pieces.

#include "parity/canonical_fingerprint.hpp"

#include <gtest/gtest.h>

#include <vector>

#include "itb/core/model.hpp"

namespace {

using itb::PlacedBrick;

TEST(CanonicalFingerprint, ThePieceTextHasOneSortedLinePerPiece) {
    const std::vector<PlacedBrick> pieces{
        {.x = 2, .y = 0, .z = 1, .w = 2, .d = 4, .h_plates = 3, .colour = 5, .notch = itb::NO_NOTCH},
        {.x = 1, .y = 3, .z = 0, .w = 2, .d = 2, .h_plates = 1, .colour = 11, .notch = 2},
    };
    EXPECT_EQ(itb::parity::canonical_piece_text(pieces), "1 3 0 2 2 1 11 2\n2 0 1 2 4 3 5 -1\n");
}

TEST(CanonicalFingerprint, TheFingerprintDoesNotDependOnThePieceOrder) {
    const PlacedBrick first{.x = 0, .y = 0, .z = 0, .w = 1, .d = 1, .h_plates = 1, .colour = 1, .notch = itb::NO_NOTCH};
    const PlacedBrick second{
        .x = 1,
        .y = 0,
        .z = 0,
        .w = 1,
        .d = 2,
        .h_plates = 1,
        .colour = 2,
        .notch = itb::NO_NOTCH,
    };
    EXPECT_EQ(itb::parity::canonical_fingerprint({first, second}), itb::parity::canonical_fingerprint({second, first}));
}

TEST(CanonicalFingerprint, TheFingerprintOfNoPieceIsTheSha256OfNothing) {
    EXPECT_EQ(itb::parity::canonical_fingerprint({}),
              "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
}

}  // namespace
