"""cpp/tools/parity/canonical_fingerprint.py (P8.2): the committed canonical fingerprints of the golden builds, which
the C++ full build test checks on all five platforms, are the ones of the committed model files, and the text format
does not depend on the order of the pieces.

    python tests/test_cpp_canonical_fingerprint.py
"""

import os
import sys

import support

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.canonical_fingerprint import PARITY_DATA_DIR, canonical_fingerprint, canonical_piece_text, stale_cases

from image_to_bricks.model import PlacedBrick


def test_committed_fingerprints_are_the_ones_of_the_committed_model_files() -> None:
    assert stale_cases(PARITY_DATA_DIR) == []


def test_the_piece_text_has_one_sorted_line_per_piece() -> None:
    pieces = [PlacedBrick(2, 0, 1, 2, 4, 3, 5), PlacedBrick(1, 3, 0, 2, 2, 1, 11, 2)]
    assert canonical_piece_text(pieces) == "1 3 0 2 2 1 11 2\n2 0 1 2 4 3 5 -1\n"  # the C++ test's text
    assert canonical_fingerprint(pieces) == canonical_fingerprint(pieces[::-1])


if __name__ == "__main__":
    support.run_tests(globals())
