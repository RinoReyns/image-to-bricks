"""cpp/tools/parity/view_fixtures.py: the sizes of the pictures of the golden robot (parity_data/views), checked
against the committed file and against what the pictures are meant to show."""

import os
import sys

import support

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.view_fixtures import VIEWS_FILE, fixture_text

MAX_FIXTURE_BYTES = 4096  # the fixture is only sizes, FX2: one short line per picture
FIGURE_SIDES = ("front", "back", "left", "right")


def _sizes() -> dict[str, tuple[int, int]]:
    sizes = {}
    for line in fixture_text().splitlines():
        if not line.startswith("#"):
            name, width, height = line.split()
            sizes[name] = (int(width), int(height))
    return sizes


def test_the_committed_file_is_what_the_tool_writes() -> None:
    assert VIEWS_FILE.read_text(encoding="utf-8") == fixture_text()


def test_the_fixture_stays_small() -> None:
    assert len(fixture_text().encode("utf-8")) <= MAX_FIXTURE_BYTES


def test_there_are_four_views_and_the_maps_of_the_build() -> None:
    names = list(_sizes())
    assert names[:4] == [f"view_{side}" for side in FIGURE_SIDES]
    maps = [int(name.removeprefix("map_")) for name in names[4:]]
    assert maps == sorted(maps)
    assert len(maps) > 1


def test_front_and_back_views_are_equally_wide_and_so_are_the_sides() -> None:
    sizes = _sizes()
    assert sizes["view_front"] == sizes["view_back"]
    assert sizes["view_left"] == sizes["view_right"]


def test_every_map_is_a_whole_number_of_stud_cells_wide() -> None:
    cell_pixels, margin_pixels = 34, 34  # fast_render.MAP_MARGIN_PX and the default cell of a layer map
    for name, (width, _) in _sizes().items():
        if name.startswith("map_"):
            assert (width - 2 * margin_pixels) % cell_pixels == 0


if __name__ == "__main__":
    support.run_tests(globals())
