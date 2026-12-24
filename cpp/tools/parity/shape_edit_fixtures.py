"""Parity fixtures of the C++ shape edits (`itb::mesh`, P3.3): small synthetic grids and what
image_to_bricks/mesh/shape_edits.py (`thicken_thin`, `widen_joints`, `thicken_sheets`, `add_prop`), drop_cells.py and
ground_overhangs.py make of them. The golden builds cover `ground_overhangs` only (robot), so these cases show every
option and branch: boxes with negative, open-ended and empty ranges (the layers of `thicken_thin` and `widen_joints` are
compared as plain numbers, every other range is a Python slice), sheets at the top and bottom layer, parts of exactly
the largest size, posts at the edge of the grid and larger than it, ties for the nearest hanging cell, and gaps and
columns exactly on their limits.

Each case `<case>` of `cpp/tests/parity_data/shape_edits/cases.json` is in the stage-file form of stage_encoding.py,
with its arrays in the blob files next to it; "function" names the Python function. The grids are seeded draws compared
with a share, or built from blocks, and the only floats are the distances of `add_prop` (sums, divisions and products),
so the outputs are the same on every platform. make_stage_fixtures.py writes them, so `--check` finds stale ones."""

from pathlib import Path
from typing import NamedTuple

import numpy as np
from numpy.typing import NDArray
from parity.fixture_pack import FixturePackWriter
from parity.stage_encoding import FixtureEncoder

from image_to_bricks.mesh import drop_cells, ground_overhangs, shape_edits
from image_to_bricks.options import Box

SHAPE_EDITS_FOLDER_NAME = "shape_edits"
SEEDED_SHAPE = (6, 7, 8)  # [z, y, x] cells of the seeded grids
SPARSE_SHARE = 0.35  # filled share: many thin cells, single-stud joints and hanging cells
DENSE_SHARE = 0.6  # filled share: columns and full 2x2 blocks
WIDEN_SEEDS = (0, 1, 2, 3)
PROP_SHARE = 0.2  # filled share of the seeded post grids: several cells hang in the lowest hanging layer
PROP_SEEDS = (0, 1, 3, 71, 280)  # 3: the squared distance decides; 71, 280: ties that only rounding breaks
PROP_SIZES = (0, 1, 2, 3, 4)
WHOLE_GRID: Box = (slice(0, 6), slice(0, 7), slice(0, 8))
MAX_JOINT_PART = 24  # the default of widen_joints; the pipeline passes no other

type BoolGrid = NDArray[np.bool_]


class _Record(NamedTuple):
    function: str
    inputs: dict[str, object]
    output: object


def _seeded_grid(seed: int, share: float, shape: tuple[int, int, int] = SEEDED_SHAPE) -> BoolGrid:
    grid: BoolGrid = np.random.RandomState(seed).random_sample(shape) < share
    return grid


def _grid_with_blocks(shape: tuple[int, int, int], *blocks: Box) -> BoolGrid:
    grid = np.zeros(shape, np.bool_)
    for block in blocks:
        grid[block] = True
    return grid


def _boxes() -> dict[str, Box]:
    """Boxes of the seeded grids whose bounds mean something else as plain numbers, as slices or when clipped."""
    return {
        "inside": (slice(1, 4), slice(2, 6), slice(1, 5)),
        "negative_layers": (slice(-3, 5), slice(0, 7), slice(0, 8)),
        "negative_last_layer": (slice(0, -1), slice(0, 7), slice(0, 8)),
        "negative_rows_and_columns": (slice(0, 6), slice(-4, -1), slice(-6, 7)),
        "past_the_end": (slice(3, 99), slice(4, 50), slice(5, 9)),
        "start_after_stop": (slice(4, 2), slice(0, 7), slice(0, 8)),
    }


def _thicken_thin_record(grid: BoolGrid, box: Box | None) -> _Record:
    output = shape_edits.thicken_thin(grid, box)
    return _Record("image_to_bricks.mesh.shape_edits.thicken_thin", {"grid": grid, "box": box}, output)


def _thicken_thin_cases() -> dict[str, _Record]:
    sparse = _seeded_grid(0, SPARSE_SHARE)
    with_empty_layer = _seeded_grid(1, DENSE_SHARE)
    with_empty_layer[2] = False
    cases = {
        "no_box": _thicken_thin_record(sparse, None),
        "empty_layer_no_box": _thicken_thin_record(with_empty_layer, None),
        "one_row_no_box": _thicken_thin_record(_seeded_grid(2, SPARSE_SHARE, (3, 1, 8)), None),
        "one_column_no_box": _thicken_thin_record(_seeded_grid(3, SPARSE_SHARE, (3, 7, 1)), None),
    }
    return cases | {f"box_{name}": _thicken_thin_record(sparse, box) for name, box in _boxes().items()}


def _widen_joints_record(grid: BoolGrid, box: Box) -> _Record:
    output = shape_edits.widen_joints(grid, box)
    return _Record("image_to_bricks.mesh.shape_edits.widen_joints", {"grid": grid, "box": box}, output)


def _part_size_grid(part: Box, support: Box) -> BoolGrid:
    """Two layers of 12 x 12 studs whose blocks touch by the one stud (5, 5)."""
    return _grid_with_blocks((2, 12, 12), part, support)


def _part_size_cases() -> dict[str, _Record]:
    """A part of exactly the largest size and one stud more, above and below a block that is too large to be a part."""
    whole: Box = (slice(0, 2), slice(0, 12), slice(0, 12))
    parts = {
        MAX_JOINT_PART: (slice(2, 6), slice(0, 6)),
        MAX_JOINT_PART + 1: (slice(1, 6), slice(1, 6)),
    }
    cases: dict[str, _Record] = {}
    for size, (rows, columns) in parts.items():
        for name, part_layer in (("above", 1), ("below", 0)):
            part = (slice(part_layer, part_layer + 1), rows, columns)
            large_block = (slice(1 - part_layer, 2 - part_layer), slice(5, 11), slice(5, 11))
            cases[f"part_of_{size}_{name}"] = _widen_joints_record(_part_size_grid(part, large_block), whole)
    return cases


def _widen_joints_cases() -> dict[str, _Record]:
    lone_stud = _grid_with_blocks((2, 4, 4), (slice(0, 2), slice(1, 2), slice(1, 2)))
    cases = {f"seed_{seed}": _widen_joints_record(_seeded_grid(seed, SPARSE_SHARE), WHOLE_GRID) for seed in WIDEN_SEEDS}
    cases |= {f"box_{name}": _widen_joints_record(_seeded_grid(0, SPARSE_SHARE), box) for name, box in _boxes().items()}
    cases["no_free_cell"] = _widen_joints_record(lone_stud, (slice(0, 2), slice(0, 4), slice(0, 4)))
    return cases | _part_size_cases()


def _thicken_sheets_cases() -> dict[str, _Record]:
    grid = _seeded_grid(4, SPARSE_SHARE)
    cases: dict[str, _Record] = {}
    for direction_name, direction in (("up", 1), ("down", -1)):
        for box_name, box in ({"whole": WHOLE_GRID} | _boxes()).items():
            output = shape_edits.thicken_sheets(grid, box, direction)
            inputs = {"grid": grid, "box": box, "direction": direction}
            cases[f"{direction_name}_{box_name}"] = _Record(
                "image_to_bricks.mesh.shape_edits.thicken_sheets", inputs, output
            )
    return cases


def _add_prop_record(grid: BoolGrid, box: Box, size: int) -> _Record:
    output = shape_edits.add_prop(grid, box, size)
    return _Record("image_to_bricks.mesh.shape_edits.add_prop", {"grid": grid, "box": box, "size": size}, output)


def _hanging_grid() -> BoolGrid:
    """A ledge at layer 4 that hangs from a wall over a low step, with a corner at the edge of the grid."""
    return _grid_with_blocks(
        SEEDED_SHAPE,
        (slice(0, 6), slice(0, 7), slice(0, 2)),
        (slice(4, 6), slice(3, 7), slice(2, 8)),
        (slice(0, 2), slice(5, 6), slice(4, 6)),
    )


def _add_prop_cases() -> dict[str, _Record]:
    hanging = _hanging_grid()
    corner: Box = (slice(0, 6), slice(6, 7), slice(7, 8))
    over_a_floating_plate = _grid_with_blocks(
        SEEDED_SHAPE, (slice(4, 5), slice(2, 4), slice(2, 4)), (slice(2, 3), slice(2, 3), slice(2, 3))
    )
    narrow = _grid_with_blocks((4, 2, 3), (slice(2, 3), slice(1, 2), slice(2, 3)))
    cases = {f"size_{size}": _add_prop_record(hanging, WHOLE_GRID, size) for size in PROP_SIZES}
    cases |= {f"box_{name}": _add_prop_record(hanging, box, 2) for name, box in _boxes().items()}
    cases |= {f"seed_{seed}": _add_prop_record(_seeded_grid(seed, PROP_SHARE), WHOLE_GRID, 2) for seed in PROP_SEEDS}
    cases["at_the_corner_of_the_grid"] = _add_prop_record(hanging, corner, 3)
    cases["stops_at_a_floating_plate"] = _add_prop_record(over_a_floating_plate, (slice(4, 5), *WHOLE_GRID[1:]), 2)
    cases["wider_than_the_grid"] = _add_prop_record(narrow, (slice(0, 4), slice(0, 2), slice(0, 3)), 4)
    return cases


def _drop_cells_cases() -> dict[str, _Record]:
    grid = _seeded_grid(5, DENSE_SHARE)
    boxes = _boxes()
    box_lists = {
        "no_box": [],
        "every_box": list(boxes.values()),  # they overlap: a cell counts for the first box that holds it
        "every_box_reversed": list(reversed(boxes.values())),
    } | {name: [box] for name, box in boxes.items()}
    return {
        name: _Record(
            "image_to_bricks.mesh.drop_cells.drop_cells_in_boxes",
            {"grid": grid, "boxes": box_list},
            drop_cells.drop_cells_in_boxes(grid, box_list),
        )
        for name, box_list in box_lists.items()
    }


def _columns_grid() -> BoolGrid:
    """Columns of 1 to 5 plates (along x) that start 0 to 4 plates in the air (along y); the last row has two gaps."""
    grid = np.zeros((10, 6, 5), np.bool_)
    for gap in range(5):
        for height in range(1, 6):
            grid[gap : gap + height, gap, height - 1] = True
    grid[1:4, 5, :] = True
    grid[6:9, 5, :] = True
    return grid


def _ground_overhangs_cases() -> dict[str, _Record]:
    grids = {"columns": _columns_grid(), "seeded": _seeded_grid(6, DENSE_SHARE)}
    limits = ((0, 3), (1, 1), (2, 3), (3, 2), (9, 0))  # (largest gap, smallest column)
    cases: dict[str, _Record] = {}
    for grid_name, grid in grids.items():
        for max_gap, min_column in limits:
            output = ground_overhangs.ground_overhangs(grid, max_gap, min_column)
            inputs = {"grid": grid, "max_gap": max_gap, "min_column": min_column}
            cases[f"{grid_name}_gap_{max_gap}_column_{min_column}"] = _Record(
                "image_to_bricks.mesh.ground_overhangs.ground_overhangs", inputs, output
            )
    return cases


def cases() -> dict[str, _Record]:
    """Every case by name; the name starts with the ported function."""
    cases_by_function = {
        "thicken_thin": _thicken_thin_cases(),
        "widen_joints": _widen_joints_cases(),
        "thicken_sheets": _thicken_sheets_cases(),
        "add_prop": _add_prop_cases(),
        "drop_cells": _drop_cells_cases(),
        "ground_overhangs": _ground_overhangs_cases(),
    }
    return {f"{function}_{name}": case for function, group in cases_by_function.items() for name, case in group.items()}


def write_shape_edit_fixtures(parity_data_dir: Path) -> Path:
    """Write parity_data_dir/shape_edits/ (which must not exist yet); returns that folder."""
    folder = parity_data_dir / SHAPE_EDITS_FOLDER_NAME
    folder.mkdir(parents=True)
    pack = FixturePackWriter(folder)
    encoder = FixtureEncoder(pack, {})
    for name, case in cases().items():
        record = {
            "function": case.function,
            "inputs": {key: encoder.encode(value, f"{name}.in.{key}") for key, value in case.inputs.items()},
            "inputs_after": {},
            "output": encoder.encode(case.output, f"{name}.out"),
        }
        encoder.write_stage(name, record)
    pack.finish()
    return folder
