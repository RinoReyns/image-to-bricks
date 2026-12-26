"""Parity fixtures of the C++ hand-built base (`itb::base`, P6.3): image_to_bricks/base/base_layout.py as
`place_hand_built_base` uses it: `choose_placement` (with a tip angle function), `place_layout`, `base_grid`,
`untied_seams` and `register_special_pieces`.

The tip angle comes from the stability check (P6.4), which C++ does not have yet. A case stands in for it with a small
function of the trial grid whose values are tenths of a thousandth of a degree (an integer divided by 10000, so many
ties and many values that Python's `round(angle, 3)` has to decide); the case stores the values in the order of the
calls, and the C++ test plays them back. A layout is rows (layer, x, y, width, depth, colour) and the notes of its
special plates (`shapes`: [piece index, text]). The output holds the placement (x, y, angle as an integer of 1/10000
degrees; empty when the layout fits nowhere), the plates in the model grid (rows x, y, z, width, depth, height,
colour), the grid after (bool as uint8), the lines `untied_seams` returns, and the stock's `have` after
`register_special_pieces` (with the number it counted). Integers and text only, so the fixtures are the same on every
platform. make_stage_fixtures.py writes them, so `--check` finds stale ones."""

from collections.abc import Callable, Sequence
from pathlib import Path
from typing import NamedTuple

import numpy as np
from numpy.typing import NDArray
from parity.layer_packer_fixtures import ledger_rows
from parity.placement_fixtures import FixtureRecord, write_records
from parity.tie_repair_fixtures import piece_rows

from image_to_bricks.base import base_layout
from image_to_bricks.base.base_layout import LayoutPiece
from image_to_bricks.stock import Stock

BASE_LAYOUT_FOLDER_NAME = "base_layout"
LAYOUT_FUNCTION = "image_to_bricks.base.base_layout.choose_placement, place_layout, base_grid, untied_seams"
ANGLE_UNITS = 10_000  # the stand-in tip angle is an integer of 1/10000 degree
ANGLE_BASE = 20_000
GREY, RED = 8, 5
SPECIAL_NOTE = "technic plate 2x8 with 7 holes"

type Layout = list[LayoutPiece]


class LayoutOutput(NamedTuple):
    """What the C++ port must give; plates and grid are null when the layout fits nowhere."""

    placement: list[int]
    untied: list[str]
    counted: int
    plates: NDArray[np.int32] | None
    grid: NDArray[np.uint8] | None


def _figure(shape: tuple[int, int, int], base_layers: int, feet: tuple[slice, slice]) -> NDArray[np.bool_]:
    """A grid with a block of cells (feet) in every layer from base_layers up; the layers below are empty."""
    grid = np.zeros(shape, bool)
    grid[base_layers:, feet[0], feet[1]] = True
    return grid


def _stand_in_tip_angle(values: list[int]) -> Callable[[NDArray[np.bool_]], float]:
    """A function of the trial grid that records its integer results (units of 1/10000 degree) in `values`."""

    def tip_angle(grid: NDArray[np.bool_]) -> float:
        total = int(np.argwhere(grid[0]).sum())
        values.append(ANGLE_BASE + 5 * (total % 7) + 10 * (total % 3))
        return values[-1] / ANGLE_UNITS

    return tip_angle


def _layout_rows(layout: Sequence[LayoutPiece]) -> NDArray[np.int32]:
    rows = [[p.layer, p.x, p.y, p.width, p.depth, p.colour] for p in layout]
    return np.asarray(rows, np.int32).reshape(-1, 6)


def _scene(name: str) -> tuple[NDArray[np.bool_], int, Layout]:
    """The figure's grid, the stand's layers and the layout of the case `name`."""
    two_layers = [
        LayoutPiece(1, 0, 0, 4, 6, GREY),
        LayoutPiece(1, 4, 0, 4, 3, GREY),
        LayoutPiece(2, 0, 0, 4, 3, GREY),
        LayoutPiece(2, 4, 0, 4, 3, GREY),
        LayoutPiece(2, 0, 3, 8, 3, RED),
    ]
    if name == "windows_untied":
        return _figure((6, 9, 12), 2, (slice(3, 6), slice(4, 9))), 2, two_layers
    if name == "fits_nowhere":
        return (
            _figure((5, 9, 12), 2, (slice(3, 6), slice(4, 9))),
            2,
            [LayoutPiece(1, 0, 0, 20, 4, GREY), LayoutPiece(2, 0, 0, 20, 4, GREY)],
        )
    three = [
        LayoutPiece(1, 0, 0, 8, 2, GREY, SPECIAL_NOTE),
        LayoutPiece(1, 0, 2, 8, 4, GREY),
        LayoutPiece(2, 0, 0, 4, 6, GREY, SPECIAL_NOTE),
        LayoutPiece(2, 4, 0, 4, 6, GREY),
        LayoutPiece(3, 0, 0, 8, 3, RED),
        LayoutPiece(3, 0, 3, 8, 3, RED, SPECIAL_NOTE),
    ]
    return _figure((7, 9, 12), 3, (slice(3, 6), slice(4, 9))), 3, three


def _case(name: str) -> tuple[str, FixtureRecord]:
    """Place the layout of the case `name` and record what the C++ port must give."""
    grid, base_layers, layout = _scene(name)
    angles: list[int] = []
    placement = base_layout.choose_placement(grid, base_layers, layout, _stand_in_tip_angle(angles))
    stock = Stock(have={(1, 8, 2, GREY): 0}, specials={(1, 2, 8, GREY, SPECIAL_NOTE): 2, (1, 8, 4, GREY, "other"): 1})
    inputs: dict[str, object] = {
        "grid": grid.astype(np.uint8),
        "base_layers": base_layers,
        "layout": _layout_rows(layout),
        "shapes": [[i, p.shape] for i, p in enumerate(layout) if p.shape],
        "tip_angles": np.asarray(angles, np.int32),
        "specials": [[*key[:4], key[4], count] for key, count in stock.specials.items()],
        "have": ledger_rows(stock.have),
    }
    after: dict[str, object] = {}
    untied = base_layout.untied_seams(layout)
    if placement is None:
        return name, FixtureRecord(LAYOUT_FUNCTION, inputs, after, LayoutOutput([], untied, 0, None, None))
    plates = base_layout.place_layout(layout, placement.grid_x, placement.grid_y)
    counted = base_layout.register_special_pieces(stock, layout)
    after["have"] = ledger_rows(stock.have)
    output = LayoutOutput(
        [placement.grid_x, placement.grid_y, round(placement.tip_angle_degrees * ANGLE_UNITS)],
        untied,
        counted,
        piece_rows(plates),
        base_layout.base_grid(grid, plates, base_layers).astype(np.uint8),
    )
    return name, FixtureRecord(LAYOUT_FUNCTION, inputs, after, output)


def write_base_layout_fixtures(parity_data_dir: Path) -> Path:
    """Write parity_data_dir/base_layout/ (which must not exist yet); returns that folder."""
    records = dict(_case(name) for name in ("windows_untied", "fits_nowhere", "special_note"))
    return write_records(parity_data_dir / BASE_LAYOUT_FOLDER_NAME, records)
