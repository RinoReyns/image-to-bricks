"""Parity fixtures of the C++ hand edits (`itb::colours`, P4.3c): small synthetic figures and what
image_to_bricks/colours/fur_ovals.py (`band_index`, `apply_front_ovals`), hand_edits.py (`apply_paints`,
`paint_front_ovals`), cape_carve.py (`_back_direction`, `carve_cape_gap`) and `_finish_colours` of colour_sampling.py
make of them. No golden build uses these options, so these cases show every rule and branch: bands of every cell of
small boxes (cells exactly on a band edge included), every front side, wall runs cut by an empty cell, ovals beyond the
grid, later ovals and paints covering earlier ones, boxes with negative or reversed bounds, capes on every side,
lines too short or not filled behind the gap, and ties between sides.

Each case `<case>` of `cpp/tests/parity_data/hand_edits/cases.json` is in the stage-file form of stage_encoding.py,
with its arrays in the blob files next to it; "function" names the Python function. The figures are built from blocks
or from seeded integer draws (`randint`) and the colours are palette ids: no float reaches an output except the share
of `_back_direction`, a count divided by a count, so the fixtures are the same on every platform. make_stage_fixtures.py
writes them, so `--check` finds stale ones."""

import contextlib
import os
from pathlib import Path
from typing import NamedTuple

import numpy as np
from numpy.typing import NDArray
from parity.fixture_pack import FixturePackWriter
from parity.stage_encoding import FixtureEncoder

from image_to_bricks.colours import cape_carve, colour_sampling, fur_ovals, hand_edits
from image_to_bricks.colours.fur_ovals import FrontOval
from image_to_bricks.mesh.voxelize import surface_mask
from image_to_bricks.options import Box, BuildOptions, ColourOptions, Paint, ShapeOptions

HAND_EDITS_FOLDER_NAME = "hand_edits"
SEEDS = (0, 1, 2)
SEEDED_SHAPE = (7, 8, 9)  # [z, y, x] cells of the seeded figures
FILLED_PERCENT = 80  # share of the cells of a seeded figure that are filled
FUR_IDS = (5, 9, 19)  # Yellow, Orange, Dark Orange: the band colours
OTHER_IDS = (6, 2)  # Black, Red: cells the ovals must leave alone
BLACK, RED, WHITE, BLUE = 6, 2, 1, 4
BAND_TABLE_SIDES = range(1, 13)  # box sides of the band table, in cells
BAND_TABLE_COUNTS = range(1, 7)  # band counts of the band table
BAND_TABLE_Z0, BAND_TABLE_H0 = 1, -2  # first cells of the band table's boxes (a negative start included)
CAPE_SHAPE = (10, 9, 9)  # [z, y, x] cells of the caped bodies
FRONTS = (None, "-y", "+y", "-x", "+x")
WALL_CELLS = (1, 2, 3)

type BoolGrid = NDArray[np.bool_]
type Colours = NDArray[np.uint8]


class _Record(NamedTuple):
    function: str
    inputs: dict[str, object]
    output: object


def _seeded_figure(seed: int, colour_ids: tuple[int, ...]) -> tuple[BoolGrid, Colours]:
    """A seeded figure: filled cells and their colours from integer draws."""
    random_state = np.random.RandomState(seed)
    grid: BoolGrid = random_state.randint(0, 100, size=SEEDED_SHAPE) < FILLED_PERCENT
    draws = random_state.randint(0, len(colour_ids), size=SEEDED_SHAPE)
    colours: Colours = np.where(grid, np.asarray(colour_ids, np.uint8)[draws], 0).astype(np.uint8)
    return grid, colours


def _fur_block() -> tuple[BoolGrid, Colours]:
    """A solid block z 0..8, y 0..4, x 0..8 of Dark Orange fur, a Black belt row at z 4, a Red cell in front at
    (2, 0, 4), an empty cell at (6, 1, 4) that cuts the wall run, and an empty front column at (1, :, 2)."""
    grid = np.ones((9, 5, 9), np.bool_)
    grid[6, 1, 4] = False
    grid[1, :, 2] = False
    colours = np.where(grid, FUR_IDS[2], 0).astype(np.uint8)
    colours[4] = np.where(grid[4], BLACK, 0)
    colours[2, 0, 4] = RED
    return grid, colours


def _band_table() -> _Record:
    """The band of every cell of every box of BAND_TABLE_SIDES x BAND_TABLE_SIDES cells (z from BAND_TABLE_Z0, h from
    BAND_TABLE_H0) with BAND_TABLE_COUNTS bands, and the cells one around it, in the loop order side z, side h,
    band count, z, h, as band + 1 (0 outside the oval: uint8 for the fixture reader)."""
    bands = []
    for side_z in BAND_TABLE_SIDES:
        for side_h in BAND_TABLE_SIDES:
            for count in BAND_TABLE_COUNTS:
                oval = FrontOval(
                    BAND_TABLE_Z0, BAND_TABLE_Z0 + side_z, BAND_TABLE_H0, BAND_TABLE_H0 + side_h, tuple(range(count))
                )
                for z in range(oval.z0 - 1, oval.z1 + 1):
                    for h in range(oval.h0 - 1, oval.h1 + 1):
                        band = fur_ovals.band_index(z, h, oval)
                        bands.append(0 if band is None else band + 1)
    inputs: dict[str, object] = {
        "sides": list(BAND_TABLE_SIDES),
        "band_counts": list(BAND_TABLE_COUNTS),
        "z0": BAND_TABLE_Z0,
        "h0": BAND_TABLE_H0,
    }
    return _Record("image_to_bricks.colours.fur_ovals.band_index", inputs, np.asarray(bands, np.uint8))


def _front_ovals_record(
    grid: BoolGrid, colours: Colours, ovals: list[FrontOval], front: str | None, wall_cells: int
) -> _Record:
    output = fur_ovals.apply_front_ovals(colours, grid, ovals, front, wall_cells)
    inputs = {"lego": colours, "grid": grid, "ovals": ovals, "front": front, "wall_cells": wall_cells}
    return _Record("image_to_bricks.colours.fur_ovals.apply_front_ovals", inputs, output)


def _front_oval_cases() -> dict[str, _Record]:
    grid, colours = _fur_block()
    whole = FrontOval(0, 9, 0, 9, FUR_IDS)
    cases = {
        f"block_front_{front or 'default'}_wall_{wall}": _front_ovals_record(grid, colours, [whole], front, wall)
        for front in FRONTS
        for wall in WALL_CELLS
    }
    cases["later_oval_covers_earlier"] = _front_ovals_record(
        grid, colours, [whole, FrontOval(2, 7, 2, 7, (FUR_IDS[1], FUR_IDS[0]))], "-y", 2
    )
    cases["oval_beyond_the_grid"] = _front_ovals_record(grid, colours, [FrontOval(-3, 14, 5, 20, FUR_IDS)], "-x", 2)
    cases["one_cell_oval"] = _front_ovals_record(grid, colours, [FrontOval(3, 4, 4, 5, FUR_IDS[:1])], "-y", 1)
    cases["no_oval"] = _front_ovals_record(grid, colours, [], "-y", 1)
    for seed in SEEDS:
        seeded_grid, seeded_colours = _seeded_figure(seed, FUR_IDS + OTHER_IDS)
        ovals = [FrontOval(0, 7, 1, 8, FUR_IDS), FrontOval(1, 5, 0, 4, FUR_IDS[::-1])]
        for front in FRONTS[1:]:
            name = f"seed_{seed}_front_{front}"
            cases[name] = _front_ovals_record(seeded_grid, seeded_colours, ovals, front, 2)
    return cases


def _paint_front_ovals_record(
    grid: BoolGrid, colours: Colours, ovals: list[FrontOval], front: str | None, shell: int
) -> _Record:
    output = hand_edits.paint_front_ovals(colours, grid, ovals, front, shell)
    inputs = {"lego": colours, "grid": grid, "ovals": ovals, "front": front, "shell_thickness_studs": shell}
    return _Record("image_to_bricks.colours.hand_edits.paint_front_ovals", inputs, output)


def _paint_front_oval_cases() -> dict[str, _Record]:
    grid, colours = _fur_block()
    ovals = [FrontOval(0, 9, 0, 9, FUR_IDS), FrontOval(1, 8, 1, 6, (FUR_IDS[0], RED))]
    return {f"shell_{shell}": _paint_front_ovals_record(grid, colours, ovals, "+y", shell) for shell in (0, 1, 3)}


def _paints_record(colours: Colours, surface: BoolGrid, grid: BoolGrid, paints: list[Paint]) -> _Record:
    output = hand_edits.apply_paints(colours, surface, grid, paints)
    inputs = {"lego": colours, "surface": surface, "grid": grid, "paints": paints}
    return _Record("image_to_bricks.colours.hand_edits.apply_paints", inputs, output)


def _paint_cases() -> dict[str, _Record]:
    middle: Box = (slice(2, 5), slice(1, 6), slice(2, 7))
    negative: Box = (slice(-3, -1), slice(-20, 3), slice(-4, 99))
    reversed_box: Box = (slice(4, 2), slice(0, 9), slice(0, 9))
    paints = {
        "surface": [Paint(middle, RED, is_deep=False)],
        "deep": [Paint(middle, RED, is_deep=True)],
        "later_covers_earlier": [
            Paint(middle, RED, is_deep=True),
            Paint(negative, WHITE, is_deep=False),
            Paint(middle, BLUE, is_deep=False),
        ],
        "negative_bounds": [Paint(negative, BLUE, is_deep=True)],
        "reversed_box": [Paint(reversed_box, BLUE, is_deep=True)],
        "none": [],
    }
    cases: dict[str, _Record] = {}
    for seed in SEEDS:
        grid, colours = _seeded_figure(seed, FUR_IDS + OTHER_IDS)
        surface = surface_mask(grid)
        for name, paint_list in paints.items():
            cases[f"seed_{seed}_{name}"] = _paints_record(colours, surface, grid, paint_list)
    return cases


def _caped_body(back_axis: int, back_sign: int) -> tuple[BoolGrid, Colours]:
    """A Red body block z 0..9, y 2..6, x 2..6 with a Black cape two cells thick on one side, over the lines 2..5 of
    the other axis (line 6 has no cape); in layers 3..6 line 3 has a hole right behind the gap (not carved) and line 4
    a White outermost cell (not cape colour)."""
    grid = np.zeros(CAPE_SHAPE, np.bool_)
    grid[:, 2:7, 2:7] = True
    colours = np.where(grid, RED, 0).astype(np.uint8)
    outermost, behind_gap = (0, 2) if back_sign < 0 else (CAPE_SHAPE[back_axis] - 1, CAPE_SHAPE[back_axis] - 3)
    cape: list[slice | int] = [slice(None), slice(2, 6), slice(2, 6)]
    cape[back_axis] = slice(0, 2) if back_sign < 0 else slice(CAPE_SHAPE[back_axis] - 2, None)
    grid[tuple(cape)] = True
    colours[tuple(cape)] = BLACK
    for line, depth, colour_id in ((3, behind_gap, None), (4, outermost, WHITE)):
        cell: list[slice | int] = [slice(3, 7), line, line]
        cell[back_axis] = depth
        grid[tuple(cell)] = colour_id is not None
        colours[tuple(cell)] = colour_id or 0
    return grid, colours


def _carve_record(grid: BoolGrid, colours: Colours, colour: ColourOptions) -> _Record:
    output = cape_carve.carve_cape_gap(grid, colours, colour=colour)
    inputs = {"grid": grid, "lego": colours, "colour": colour}
    return _Record("image_to_bricks.colours.cape_carve.carve_cape_gap", inputs, output)


def _back_direction_record(grid: BoolGrid, colours: Colours, z0: int, z1: int, carve_colour_id: int) -> _Record:
    output = cape_carve._back_direction(grid, colours, z0, z1, carve_colour_id)
    inputs = {"grid": grid, "lego": colours, "z0": z0, "z1": z1, "carve_colour_id": carve_colour_id}
    return _Record("image_to_bricks.colours.cape_carve._back_direction", inputs, output)


def _carve_cases() -> dict[str, _Record]:
    cases: dict[str, _Record] = {}
    heights = {"default": (0.22, 0.48), "whole": (0.0, 1.0), "upper": (0.5, 0.9)}
    for axis, axis_name in ((cape_carve.Y_AXIS, "y"), (cape_carve.X_AXIS, "x")):
        for sign in (-1, 1):
            grid, colours = _caped_body(axis, sign)
            side = f"{axis_name}{'+' if sign > 0 else '-'}"
            for name, (lowest, highest) in heights.items():
                colour = ColourOptions(carve_gap=True, carve_from_height=lowest, carve_to_height=highest)
                cases[f"cape_{side}_{name}"] = _carve_record(grid, colours, colour)
            cases[f"back_direction_cape_{side}"] = _back_direction_record(grid, colours, 0, 10, BLACK)
    block = np.ones((4, 4, 4), np.bool_)
    cases["back_direction_tie_takes_the_first_side"] = _back_direction_record(
        block, np.full(block.shape, BLACK, np.uint8), 1, 3, BLACK
    )
    cases["back_direction_no_cape_colour"] = _back_direction_record(
        block, np.full(block.shape, RED, np.uint8), 0, 4, BLACK
    )
    for seed in SEEDS:
        grid, colours = _seeded_figure(seed, (BLACK, BLACK, RED, WHITE))
        cases[f"seed_{seed}"] = _carve_record(grid, colours, ColourOptions(carve_gap=True, carve_to_height=1.0))
        cases[f"back_direction_seed_{seed}"] = _back_direction_record(grid, colours, 2, 6, BLACK)
    return cases


def _finish_record(colours: Colours, grid: BoolGrid, surface: BoolGrid, options: BuildOptions) -> _Record:
    output = colour_sampling._finish_colours(colours, grid, surface, options)
    inputs = {"lego": colours, "grid": grid, "surface": surface, "options": options}
    return _Record("image_to_bricks.colours.colour_sampling._finish_colours", inputs, output)


def _finish_cases() -> dict[str, _Record]:
    every_edit = BuildOptions(
        colour=ColourOptions(
            colour_alias={RED: BLUE, BLUE: WHITE},
            front_ovals=[FrontOval(0, 7, 0, 9, FUR_IDS)],
            paints=[
                Paint((slice(1, 3), slice(0, 4), slice(0, 9)), RED, is_deep=False),
                Paint((slice(5, 7), slice(2, 5), slice(3, 6)), BLACK, is_deep=True),
            ],
        ),
        shape=ShapeOptions(front="+x", shell_thickness_studs=2),
    )
    cases: dict[str, _Record] = {}
    for seed in SEEDS:
        grid, colours = _seeded_figure(seed, FUR_IDS + OTHER_IDS)
        surface = surface_mask(grid)
        hidden_unknown = np.where(surface, colours, 0).astype(np.uint8)  # hidden cells take the nearest surface colour
        cases[f"seed_{seed}_defaults"] = _finish_record(hidden_unknown, grid, surface, BuildOptions())
        cases[f"seed_{seed}_every_edit"] = _finish_record(hidden_unknown, grid, surface, every_edit)
    return cases


def cases() -> dict[str, _Record]:
    """Every case by name; the name starts with the ported function."""
    cases_by_function = {
        "front_ovals": _front_oval_cases(),
        "paint_front_ovals": _paint_front_oval_cases(),
        "paints": _paint_cases(),
        "carve": _carve_cases(),
        "finish_colours": _finish_cases(),
    }
    named = {
        f"{function}_{name}": case for function, group in cases_by_function.items() for name, case in group.items()
    }
    return {"band_index_table": _band_table()} | named


def write_hand_edit_fixtures(parity_data_dir: Path) -> Path:
    """Write parity_data_dir/hand_edits/ (which must not exist yet); returns that folder."""
    folder = parity_data_dir / HAND_EDITS_FOLDER_NAME
    folder.mkdir(parents=True)
    pack = FixturePackWriter(folder)
    encoder = FixtureEncoder(pack, {})
    with open(os.devnull, "w", encoding="utf-8") as devnull, contextlib.redirect_stdout(devnull):
        recorded = cases()  # the hand edits print a line per paint, oval and carve
    for name, case in recorded.items():
        record = {
            "function": case.function,
            "inputs": {key: encoder.encode(value, f"{name}.in.{key}") for key, value in case.inputs.items()},
            "inputs_after": {},
            "output": encoder.encode(case.output, f"{name}.out"),
        }
        encoder.write_stage(name, record)
    pack.finish()
    return folder
