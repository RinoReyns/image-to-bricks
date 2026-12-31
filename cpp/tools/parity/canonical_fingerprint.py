"""The canonical fingerprint of a build (docs/cpp_port/PLAN.md 4.1, level 3): the sha256 of its sorted piece list in a
fixed text format, the same on every platform. The C++ test (cpp/tests/parity/canonical_fingerprint.cpp and
full_build_fixture_test.cpp) builds every golden model from its GLB file and compares its fingerprint with the committed
`cpp/tests/parity_data/golden/<case>.fingerprint.txt`; this tool writes those files from the committed model files of
the golden builds (`<case>/build_model.model.json`), so nothing in them is typed by hand.

    python cpp/tools/parity/canonical_fingerprint.py            write the files
    python cpp/tools/parity/canonical_fingerprint.py --check    change nothing; exit 1 when a file is stale
"""

import argparse
import hashlib
import sys
from collections.abc import Sequence
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))  # cpp/tools, for the package parity
sys.path.insert(0, str(Path(__file__).resolve().parents[3]))  # the project folder, for image_to_bricks

from parity.model_json import model_from_json_text
from parity.stage_model import MODEL_FILE_NAME

from image_to_bricks.model import PlacedBrick

PARITY_DATA_DIR = Path(__file__).resolve().parents[2] / "tests" / "parity_data"
GOLDEN_FOLDER_NAME = "golden"
FINGERPRINT_SUFFIX = ".fingerprint.txt"
GOLDEN_MODEL_CASES = ("robot", "frog", "bear")  # the golden builds the C++ full build test makes (Gate P6)
EXIT_UP_TO_DATE = 0
EXIT_STALE = 1


def canonical_piece_text(pieces: Sequence[PlacedBrick]) -> str:
    """One line "x y z w d h_plates colour notch" per piece, the lines sorted, each ended by a newline."""
    lines = sorted(
        f"{piece.x} {piece.y} {piece.z} {piece.w} {piece.d} {piece.h_plates} {piece.color} {piece.notch}\n"
        for piece in pieces
    )
    return "".join(lines)


def canonical_fingerprint(pieces: Sequence[PlacedBrick]) -> str:
    """The sha256 of canonical_piece_text, in lowercase hex."""
    return hashlib.sha256(canonical_piece_text(pieces).encode("ascii")).hexdigest()


def fingerprint_path(parity_data_dir: Path, case_name: str) -> Path:
    """The committed fingerprint file of a golden case."""
    return parity_data_dir / GOLDEN_FOLDER_NAME / f"{case_name}{FINGERPRINT_SUFFIX}"


def fresh_fingerprint_text(parity_data_dir: Path, case_name: str) -> str:
    """The text of the fingerprint file of a case, from its committed model file."""
    model_text = (parity_data_dir / case_name / MODEL_FILE_NAME).read_text(encoding="utf-8")
    return canonical_fingerprint(model_from_json_text(model_text).bricks) + "\n"


def stale_cases(parity_data_dir: Path) -> list[str]:
    """The golden cases whose fingerprint file is missing or differs from its model file."""
    stale = []
    for case_name in GOLDEN_MODEL_CASES:
        path = fingerprint_path(parity_data_dir, case_name)
        if not path.is_file() or path.read_text(encoding="utf-8") != fresh_fingerprint_text(parity_data_dir, case_name):
            stale.append(case_name)
    return stale


def write_fingerprint_files(parity_data_dir: Path) -> list[Path]:
    """Writes the fingerprint file of every golden case (LF line end on every OS); returns their paths."""
    paths = []
    for case_name in GOLDEN_MODEL_CASES:
        path = fingerprint_path(parity_data_dir, case_name)
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(fresh_fingerprint_text(parity_data_dir, case_name), encoding="utf-8", newline="\n")
        paths.append(path)
    return paths


def main(arguments: Sequence[str]) -> int:
    """The command line; returns the exit code."""
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--check", action="store_true", help="change nothing; fail when a committed file is stale")
    parser.add_argument("--parity-data-dir", type=Path, default=PARITY_DATA_DIR)
    options = parser.parse_args(arguments)
    if not options.check:
        for path in write_fingerprint_files(options.parity_data_dir):
            print(f"  -> {path}")
        return EXIT_UP_TO_DATE
    stale = stale_cases(options.parity_data_dir)
    print(f"stale fingerprint files: {', '.join(stale)}" if stale else "fingerprint files are up to date")
    return EXIT_STALE if stale else EXIT_UP_TO_DATE


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
