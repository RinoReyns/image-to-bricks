"""Parity fixtures of the C++ gap and pinhole fixes (`itb::colours`, P4.3a): small synthetic grids and what
image_to_bricks/colours/gap_spurs.py (`open_gaps`), pinholes.py (`fill_pinholes`), corner_joins.py (`join_corners`) and
`fix_gaps_and_pinholes` of image_to_bricks/mesh/shape_edits.py make of them. The golden builds turn these fixes on, but
they change no cell there, so these cases show every rule and branch: spurs at the lowest and highest layer, with a cell
above or below, tips that link nothing; holes of exactly the limit and one more, both directions of sight, a hole whose
middle line touches nothing; corner steps between parts of exactly the limit and one more, bodies joined exactly
JOIN_SLAB_LAYERS layers away and one layer further, ties between the two cells between; and the colours of added,
grounded and dropped cells.

Each case `<case>` of `cpp/tests/parity_data/gap_fixes/cases.json` is in the stage-file form of stage_encoding.py, with
its arrays in the blob files next to it; "function" names the Python function. The grids are seeded uniform draws
compared with a share, or built from blocks, and the colours are seeded integers: no float reaches an output, so the
fixtures are the same on every platform. make_stage_fixtures.py writes them, so `--check` finds stale ones."""

import contextlib
import os
from dataclasses import replace
from pathlib import Path
from typing import NamedTuple

import numpy as np
from numpy.typing import NDArray
from parity.fixture_pack import FixturePackWriter
from parity.stage_encoding import FixtureEncoder

from image_to_bricks.colours import corner_joins, gap_spurs, pinholes
from image_to_bricks.mesh import shape_edits
from image_to_bricks.options import Box, ShapeOptions

GAP_FIXES_FOLDER_NAME = "gap_fixes"
SEEDED_SHAPE = (6, 9, 10)  # [z, y, x] cells of the seeded grids
SPARSE_SHARE = 0.35  # filled share: many single cells, spurs and corner steps
SHEET_SHARE = 0.1  # filled share of the cells added to the sheets for the whole fix (keeps small holes)
MISSING_SHARE = 0.15  # share of the cells missing from the seeded sheets
SEEDS = (0, 1, 2, 3, 4)
PINHOLE_LIMITS = (1, 2, 3, 6)
CORNER_LIMITS = (1, 3, 8)
COLOUR_IDS = (1, 2, 5, 11, 26)  # palette ids drawn for the colour grids
SLAB = corner_joins.JOIN_SLAB_LAYERS

type BoolGrid = NDArray[np.bool_]


class _Record(NamedTuple):
    function: str
    inputs: dict[str, object]
    output: object


def _seeded_grid(seed: int, share: float, shape: tuple[int, int, int] = SEEDED_SHAPE) -> BoolGrid:
    grid: BoolGrid = np.random.RandomState(seed).random_sample(shape) < share
    return grid


def _seeded_colours(seed: int, shape: tuple[int, ...]) -> NDArray[np.uint8]:
    draws = np.random.RandomState(seed).randint(0, len(COLOUR_IDS), size=shape)
    colours: NDArray[np.uint8] = np.asarray(COLOUR_IDS, np.uint8)[draws]
    return colours


def _grid_from_layers(*layers: tuple[str, ...]) -> BoolGrid:
    """A grid from text layers (the lowest first), one string per row, '#' = filled."""
    return np.array([[[cell == "#" for cell in row] for row in layer] for layer in layers], np.bool_)


EMPTY_LAYER = ("......", "......", "......", "......")
BOOTS = ("##.##.", "##.##.", "###...", "##....")  # the cell (2, 2) closes the gap at a corner
TIP = ("##....", "###...", "##....", "......")  # the cell (1, 2) sticks out and links nothing
SPUR_ABOVE = ("......", "......", "..#...", "......")


def _open_gaps_record(grid: BoolGrid) -> _Record:
    return _Record("image_to_bricks.colours.gap_spurs.open_gaps", {"grid": grid}, gap_spurs.open_gaps(grid))


def _open_gaps_cases() -> dict[str, _Record]:
    cases = {
        "spur_in_the_only_layer": _open_gaps_record(_grid_from_layers(BOOTS)),
        "spur_in_the_middle_layer": _open_gaps_record(_grid_from_layers(EMPTY_LAYER, BOOTS, EMPTY_LAYER)),
        "spur_with_a_cell_above": _open_gaps_record(_grid_from_layers(BOOTS, SPUR_ABOVE)),
        "spur_with_a_cell_below": _open_gaps_record(_grid_from_layers(SPUR_ABOVE, BOOTS)),
        "tip_links_nothing": _open_gaps_record(_grid_from_layers(TIP)),
        "two_spurs_side_by_side": _open_gaps_record(_grid_from_layers(("#.#.#.", "#.#.#.", ".#.#..", "......"))),
    }
    seeded = {f"seed_{seed}": _open_gaps_record(_seeded_grid(seed, SPARSE_SHARE)) for seed in SEEDS}
    return cases | seeded


def _fill_pinholes_record(grid: BoolGrid, max_cells: int) -> _Record:
    output = pinholes.fill_pinholes(grid, max_cells)
    return _Record("image_to_bricks.colours.pinholes.fill_pinholes", {"grid": grid, "max_cells": max_cells}, output)


def _wall_with_hole(hole: Box, shape: tuple[int, int, int] = (5, 6, 7), depth: int = 3) -> BoolGrid:
    """A wall one cell thick at row `depth` (seen along y) with a hole; a second wall behind it at x = 0."""
    grid = np.zeros(shape, np.bool_)
    grid[:, depth, :] = True
    grid[:, :, 0] = True
    grid[hole] = False
    return grid


def _staircase_sheet() -> BoolGrid:
    """A sheet that runs diagonally through the grid, as a voxelised brim, with one cell missing."""
    grid = np.zeros((5, 8, 8), np.bool_)
    for z in range(5):
        for step in range(8):
            grid[z, step, step] = True
    grid[2, 4, 4] = False
    return grid


def _seeded_sheets(seed: int) -> BoolGrid:
    """Two thin sheets with gaps, as voxelised brims: one across y (a row per layer and column, wandering by at most a
    cell), one across x; about MISSING_SHARE of their cells are missing."""
    random_state = np.random.RandomState(seed)
    grid = np.zeros(SEEDED_SHAPE, np.bool_)
    layers, rows, columns = SEEDED_SHAPE
    rows_of_sheet = np.clip(2 + np.cumsum(random_state.randint(-1, 2, size=(layers, columns)), axis=1), 0, rows - 1)
    columns_of_sheet = np.clip(6 + np.cumsum(random_state.randint(-1, 2, size=(layers, rows)), axis=1), 0, columns - 1)
    kept = random_state.random_sample((2, layers, max(rows, columns))) >= MISSING_SHARE
    for z in range(layers):
        for x in range(columns):
            grid[z, rows_of_sheet[z, x], x] = kept[0, z, x]
        for y in range(rows):
            grid[z, y, columns_of_sheet[z, y]] |= kept[1, z, y]
    return grid


def _fill_pinholes_cases() -> dict[str, _Record]:
    one_hole: Box = (slice(2, 3), slice(3, 4), slice(3, 4))
    three_holes: Box = (slice(1, 4), slice(3, 4), slice(3, 4))
    square_hole: Box = (slice(1, 4), slice(3, 4), slice(2, 5))
    cases = {
        "one_cell_hole": _fill_pinholes_record(_wall_with_hole(one_hole), 1),
        "hole_of_the_limit": _fill_pinholes_record(_wall_with_hole(three_holes), 3),
        "hole_over_the_limit": _fill_pinholes_record(_wall_with_hole(three_holes), 2),
        "middle_of_a_square_hole_touches_nothing": _fill_pinholes_record(_wall_with_hole(square_hole), 9),
        "diagonal_sheet": _fill_pinholes_record(_staircase_sheet(), 3),
    }
    for seed in SEEDS:
        for limit in PINHOLE_LIMITS:
            cases[f"seed_{seed}_limit_{limit}"] = _fill_pinholes_record(_seeded_sheets(seed), limit)
    return cases


def _join_corners_record(grid: BoolGrid, max_part_cells: int) -> _Record:
    output = corner_joins.join_corners(grid, max_part_cells)
    inputs = {"grid": grid, "max_part_cells": max_part_cells}
    return _Record("image_to_bricks.colours.corner_joins.join_corners", inputs, output)


def _corner_step(body_layer: int, part_cells: int = 2, top_rows: slice = slice(0, 2)) -> BoolGrid:
    """In layer 0 two parts of `part_cells` cells touch at a corner: row 0 ends at x = 3, row 1 starts at x = 4.
    Columns at both outer ends and the rows `top_rows` of layer body_layer join them into one body (none when
    body_layer is 0)."""
    grid = np.zeros((body_layer + 1, 2, 8), np.bool_)
    grid[0, 0, 4 - part_cells : 4] = True
    grid[0, 1, 4 : 4 + part_cells] = True
    if body_layer > 0:
        grid[:, 0, 4 - part_cells] = True
        grid[:, 1, 3 + part_cells] = True
        grid[body_layer, top_rows, 4 - part_cells : 4 + part_cells] = True
    return grid


def _join_corners_cases() -> dict[str, _Record]:
    cases = {
        "body_at_the_slab_edge": _join_corners_record(_corner_step(SLAB), 3),
        "body_one_layer_too_far": _join_corners_record(_corner_step(SLAB + 1), 3),
        "no_body": _join_corners_record(_corner_step(0), 3),
        "part_of_the_limit": _join_corners_record(_corner_step(1, 3), 3),
        "part_over_the_limit": _join_corners_record(_corner_step(1, 4), 3),
        "tie_between_the_two_cells": _join_corners_record(_corner_step(1), 3),
        "more_neighbours_beside": _join_corners_record(_corner_step(1, top_rows=slice(0, 1)), 3),
        "more_neighbours_in_the_other_row": _join_corners_record(_corner_step(1, top_rows=slice(1, 2)), 3),
        "staircase_in_the_top_layer": _join_corners_record(_corner_step(1)[::-1].copy(), 3),
        "mirrored_staircase": _join_corners_record(_corner_step(1)[:, :, ::-1].copy(), 3),
    }
    for seed in SEEDS:
        for limit in CORNER_LIMITS:
            cases[f"seed_{seed}_limit_{limit}"] = _join_corners_record(_seeded_grid(seed, SPARSE_SHARE), limit)
    return cases


def _fix_record(grid: BoolGrid, colours: NDArray[np.uint8], shape: ShapeOptions) -> _Record:
    output = shape_edits.fix_gaps_and_pinholes(grid, colours, shape)
    inputs = {"grid": grid, "lego": colours, "shape": shape}
    return _Record("image_to_bricks.mesh.shape_edits.fix_gaps_and_pinholes", inputs, output)


def _fix_settings() -> dict[str, ShapeOptions]:
    every_fix = ShapeOptions(
        open_gaps=True, fill_pinholes_max_cells=3, join_corners_max_cells=3, ground_overhangs_max_plates=2
    )
    drop_boxes: list[Box] = [(slice(0, 2), slice(0, 4), slice(0, 5)), (slice(3, 99), slice(-3, 99), slice(0, 10))]
    return {
        "nothing": ShapeOptions(),
        "open_gaps": ShapeOptions(open_gaps=True),
        "pinholes": ShapeOptions(fill_pinholes_max_cells=3),
        "corners": ShapeOptions(join_corners_max_cells=3),
        "overhangs": ShapeOptions(ground_overhangs_max_plates=2, ground_min_column_plates=1),
        "drop_boxes": ShapeOptions(drop_boxes=drop_boxes),
        "every_fix": every_fix,
        "every_fix_and_drop_boxes": replace(every_fix, drop_boxes=drop_boxes),
        "drop_everything": ShapeOptions(
            fill_pinholes_max_cells=3, drop_boxes=[(slice(0, 99), slice(0, 99), slice(0, 99))]
        ),
    }


def _fix_gaps_and_pinholes_cases() -> dict[str, _Record]:
    cases: dict[str, _Record] = {}
    for seed in SEEDS[:3]:
        grid = _seeded_grid(seed, SHEET_SHARE) | _seeded_sheets(seed)
        colours = np.where(grid, _seeded_colours(seed, grid.shape), 0).astype(np.uint8)
        for name, settings in _fix_settings().items():
            cases[f"seed_{seed}_{name}"] = _fix_record(grid, colours, settings)
    return cases


def cases() -> dict[str, _Record]:
    """Every case by name; the name starts with the ported function."""
    cases_by_function = {
        "open_gaps": _open_gaps_cases(),
        "fill_pinholes": _fill_pinholes_cases(),
        "join_corners": _join_corners_cases(),
        "fix_gaps_and_pinholes": _fix_gaps_and_pinholes_cases(),
    }
    return {f"{function}_{name}": case for function, group in cases_by_function.items() for name, case in group.items()}


def write_gap_fix_fixtures(parity_data_dir: Path) -> Path:
    """Write parity_data_dir/gap_fixes/ (which must not exist yet); returns that folder."""
    folder = parity_data_dir / GAP_FIXES_FOLDER_NAME
    folder.mkdir(parents=True)
    pack = FixturePackWriter(folder)
    encoder = FixtureEncoder(pack, {})
    with open(os.devnull, "w", encoding="utf-8") as devnull, contextlib.redirect_stdout(devnull):
        recorded = cases()  # fix_gaps_and_pinholes prints a line per fix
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
