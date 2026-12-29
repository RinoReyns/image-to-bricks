"""cpp/tools/parity/step_picture_fixtures.py: the step pictures of the golden robot (parity_data/views), checked
against the committed file and against what the pictures are meant to be."""

import os
import sys

import numpy as np
import support

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.step_picture_fixtures import PICTURES_FILE, fixture_text, scene_digest

MAX_FIXTURE_BYTES = 8192  # FX2: one short line per picture
ISOMETRIC_VIEW_COUNT = 4


def _lines() -> list[list[str]]:
    return [line.split() for line in fixture_text().splitlines() if not line.startswith("#")]


def test_the_committed_file_is_what_the_tool_writes() -> None:
    assert PICTURES_FILE.read_text(encoding="utf-8") == fixture_text()


def test_the_fixture_stays_small() -> None:
    assert len(fixture_text().encode("utf-8")) <= MAX_FIXTURE_BYTES


def test_only_the_isometric_pictures_have_a_scene_digest() -> None:
    for fields in _lines():
        is_isometric = (
            "_view_" in fields[0] or "cumulative/" in fields[0] or fields[0].endswith(("_left.png", "_right.png"))
        )
        assert len(fields) == (4 if is_isometric else 3), fields


def test_the_four_isometric_views_show_one_scene_and_the_overview_is_two_by_two() -> None:
    lines = {fields[0]: fields for fields in _lines()}
    views = [fields for name, fields in lines.items() if "_isometric_" in name and not name.endswith("overview.png")]
    overview = lines["layers/robot_isometric_overview.png"]
    assert len(views) == ISOMETRIC_VIEW_COUNT
    assert len({fields[3] for fields in views}) == 1
    assert (int(overview[1]), int(overview[2])) == (
        2 * max(int(f[1]) for f in views),
        2 * max(int(f[2]) for f in views),
    )


def test_the_digest_covers_only_the_filled_cells() -> None:
    filled = np.array([[[True, False]]])
    colours = np.zeros((1, 1, 2, 3), np.uint8)
    numbers = np.array([[[1, 0]]], np.int32)
    changed_empty_cell = colours.copy()
    changed_empty_cell[0, 0, 1] = 255
    changed_filled_cell = colours.copy()
    changed_filled_cell[0, 0, 0] = 255
    assert scene_digest(filled, colours, numbers) == scene_digest(filled, changed_empty_cell, numbers)
    assert scene_digest(filled, colours, numbers) != scene_digest(filled, changed_filled_cell, numbers)


if __name__ == "__main__":
    support.run_tests(globals())
