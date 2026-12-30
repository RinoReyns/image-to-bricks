"""cpp/tools/parity/pdf_page_fixtures.py: the pages of the golden robot's and bear's instruction PDF
(parity_data/views), checked against the committed file, and the reader of reportlab's page code."""

import functools
import os
import sys

import support

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.pdf_page_fixtures import PAGES_FILE, PICTURE_MARK, PageReader, fixture_text, full_precision, page_line

MAX_FIXTURE_BYTES = 8192  # FX2: one short line per page
FONT_NAMES = {"/F1": "Helvetica"}


@functools.cache
def _fixture_text() -> str:
    return fixture_text()


def test_the_committed_file_is_what_the_tool_writes() -> None:
    assert PAGES_FILE.read_text(encoding="utf-8") == _fixture_text()


def test_the_fixture_stays_small() -> None:
    assert len(_fixture_text().encode("utf-8")) <= MAX_FIXTURE_BYTES


def test_every_page_of_both_cases_has_a_line() -> None:
    cases = [line.split()[0] for line in _fixture_text().splitlines() if not line.startswith("#")]
    assert set(cases) == {"robot", "bear"}


def test_text_moves_by_the_page_matrix_and_by_the_text_shown_before() -> None:
    code = ["q 1 0 0 1 42 700 cm", "0 0 0 rg BT /F1 10 Tf 12 TL 1 0 0 1 0 2 Tm (AB) Tj (C) Tj T* (D) Tj ET Q"]
    records = PageReader(FONT_NAMES).read(code)
    assert records == [
        "T 42.00 702.00 Helvetica 10 0.000 0.000 0.000 0.000 AB",
        "T 55.34 702.00 Helvetica 10 0.000 0.000 0.000 0.000 C",
        "T 42.00 690.00 Helvetica 10 0.000 0.000 0.000 0.000 D",
    ]


def test_word_space_widens_every_space_of_the_text() -> None:
    code = ["BT /F1 10 Tf 2 Tw 1 0 0 1 0 0 Tm (a b) Tj (c) Tj ET"]
    records = PageReader(FONT_NAMES).read(code)
    assert records[1].split()[1] == "15.90"  # "a b" is 13.90 wide at 10 points, plus 2 for its one space


def test_rectangles_lines_and_pictures_are_placed_by_the_page_matrix() -> None:
    code = [
        "q 1 0 0 1 10 20 cm .5 .5 .5 rg n 0 18 30 -18 re f* 1 0 0 RG .5 w n 0 0 m 30 0 l S",
        PICTURE_MARK + "layers/layer_001.png",
        "q 100 0 0 50 5 6 cm /FormXob.x Do Q Q",
    ]
    assert PageReader(FONT_NAMES).read(code) == [
        "R 10.00 20.00 30.00 18.00 0.500 0.500 0.500",
        "L 10.00 20.00 40.00 20.00 0.50 1.000 0.000 0.000",
        "P 15.00 26.00 100.00 50.00 layers/layer_001.png",
    ]


def test_full_precision_writes_every_digit() -> None:
    assert full_precision(0.1, 1 / 3) == "0.1 0.3333333333333333"
    assert full_precision((1, 2)) == "1.0 2.0"


def test_a_page_line_counts_each_kind_of_record() -> None:
    fields = page_line("robot", 3, ["T a", "T b", "P c", "L d"]).split()
    assert fields[:6] == ["robot", "3", "2", "1", "0", "1"]


if __name__ == "__main__":
    support.run_tests(globals())
