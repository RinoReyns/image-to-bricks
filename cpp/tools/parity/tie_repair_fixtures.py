"""Parity fixtures of the C++ tie repair (`itb::packing::repair`, `sample_tilings` and `itb::numeric::PythonSet`,
P5.3, with the 1x1 clean-up of P5.4): what image_to_bricks/packing/tie_repair.py `repair` (with joint_retile.py's
re-tiling and cleanup.py's clean-up) makes of the pieces of the golden models, the random tilings of
`sample_tilings`, and the order in which CPython lists the items of a set (tie_repair.py walks sets of pieces and
studs, and their order decides which repair is tried first).

The golden cases repair the pieces optimize_brick_placement hands to `repair` in the robot, frog and bear builds: the
figure pieces (which the C++ test packs itself from the golden pack, as placement_fixtures.py checks) and the stand's
pieces (P6, stored here), with the build's own repair options and switches: hang_min 1 (more weak joints, the
re-tilings of joint_retile), the stock switched, no ties (only the removal of floating groups), a retile box, and the
figure pieces alone with nothing visible and no fill cells. A golden case names the golden pack and stage
(`golden_case`, `stage`) and the public stock; it stores the stand's pieces and the stock ledger the repair starts
from. The repair options are the build's (robot, frog and bear run `--cleanup-small`).

Each case of `cpp/tests/parity_data/tie_repair/cases.json` is in the stage-file form of stage_encoding.py. Pieces are
int32 rows (x, y, z, width, depth, height, colour); a ledger is rows (height, long side, short side, colour, count).
Every value is an integer, so the fixtures are the same on every platform. make_stage_fixtures.py writes them, so
`--check` finds stale ones."""

import contextlib
import dataclasses
import io
from collections.abc import Callable, Sequence
from functools import cache
from pathlib import Path
from typing import Any, NamedTuple
from unittest import mock

import numpy as np
import support
import test_golden_builds
from numpy.typing import NDArray
from parity.layer_packer_fixtures import GOLDEN_MODELS, PLACEMENT_STAGE, PUBLIC_STOCK_NAME, ledger_rows
from parity.parallel_jobs import Job, run_jobs
from parity.placement_fixtures import FixtureRecord, golden_cells, pack_figure, write_records

from image_to_bricks import cli
from image_to_bricks.model import PlacedBrick
from image_to_bricks.options import BuildOptions, RepairOptions
from image_to_bricks.packing import placement, tie_repair
from image_to_bricks.packing.assembly import SIZES
from image_to_bricks.packing.joint_retile import sample_tilings
from image_to_bricks.packing.placement import PackingCells
from image_to_bricks.stock import Stock

TIE_REPAIR_FOLDER_NAME = "tie_repair"
REPAIR_FUNCTION = "image_to_bricks.packing.tie_repair.repair"
TILINGS_FUNCTION = "image_to_bricks.packing.joint_retile.sample_tilings"
SET_ORDER_FUNCTION = "iteration order of a CPython set (set.add, then set(frozenset(...)))"
SET_SEED = 53  # seed of the drawn sets
SET_SIZES = (1, 2, 4, 5, 6, 9, 13, 20, 33, 60, 120, 400)  # items added per drawn set (duplicates are drawn too)
TILING_SEED = 54  # seed of the drawn tiling regions
TILING_CELLS = (6, 17, 30)  # studs of the drawn regions (30 = RETILE_MAX_CELLS)
TILINGS_WANTED = 400  # RETILE_SAMPLES
RETILE_BOX_LAYERS = 3  # the retile box of the robot case starts this many layers above the base
SCENE_SHAPE = (6, 5, 6)  # layers, rows, columns of a drawn scene
SCENE_COLOURS = (1, 5, 21, 26)  # colour ids of a drawn scene
SCENE_BASE_LAYERS = 2  # plate layers of the stand in a drawn scene with an odd seed
SCENE_FILLED_PERCENT = (55, 80)  # a drawn scene fills this share of its cells (drawn in the range)
SCENE_VISIBLE_PERCENT = 60  # share of the filled cells that are visible
SCENE_FILL_PERCENT = 50  # share of the empty cells that a piece may grow into
# Drawn scenes where an ordering detail of Python's repair decides the result (the golden models never meet one):
# name -> (seed, hang_min, uses the public stock).
SCENES = {
    "scene_2": (2, 1, False),  # the copy order of set(frozenset(...)) of a loose group
    "scene_5_stock": (5, 1, True),  # the 6th spanning piece of a neighbour pair
    "scene_5_hang_min_2": (5, 2, True),  # the layer above a weak joint re-tiled before the layer below
    "scene_20_stock": (20, 1, True),  # the order a re-tiling removes pieces in (it orders the contacts on rollback)
}
BLOCK_LAYERS = 4  # layers of a block scene
BLOCK_SIDE = 10  # rows and columns of a block scene
BLOCK_COLOURS = (1, 5)  # colour ids of a block scene
BLOCKS_PER_LAYER = 3  # rectangles drawn per layer
BLOCK_SIDES = (2, 7)  # a drawn rectangle's sides (range)
CLEANUP_STACKS, CLEANUP_SEAMS = 2, 6  # the clean-up allowance of a clean-up scene (the robot build's)
# Block scenes where an ordering detail of the 1x1 clean-up decides the result: name -> seed. Each repairs with the
# public stock, no ties, hang_min 1 and the allowance above, so only the clean-up and the re-merge run.
VARIANT_COUNT = 6  # the build's own repair and five switches of it (_variants)
CLEANUP_SCENES = {
    "cleanup_blocks_1": 1,  # the order a re-tiling removes the group's pieces in (the stock ledger's order)
    "cleanup_blocks_21": 21,  # a group of exactly MAX_GROUP_CELLS cells
}


class _RepairInput(NamedTuple):
    """What repair gets in a golden build: the target, the pieces (figure first, then the stand), the options and the
    stock ledger (None without a stock), plus how many pieces the figure has."""

    target: tie_repair.RepairTarget
    bricks: list[PlacedBrick]
    options: RepairOptions
    stock: Stock | None
    figure_count: int


class _RepairOutput(NamedTuple):
    """The pieces after repair, the counts (ties, grown, recoloured, re-tilings), the dropped pieces, the merged
    stacks, and the scores before and after. The grid after repair is not stored: it is the input grid without the
    dropped pieces' cells and with the cells of the pieces after repair (repaired_grid checks that)."""

    pieces: NDArray[np.int32]
    counts: list[int]
    dropped: NDArray[np.int32]
    merged: int
    before: list[int]
    after: list[int]


class _SetOrder(NamedTuple):
    """The items of the drawn sets in CPython's order, and of their copies set(frozenset(...)), one set after the
    other."""

    order: NDArray[np.int64]
    copy_order: NDArray[np.int64]


class _CapturedCallError(Exception):
    """Raised by the stand-in of tie_repair.repair to stop optimize_brick_placement once its input is captured."""


def piece_rows(bricks: Sequence[PlacedBrick]) -> NDArray[np.int32]:
    """Pieces as rows (x, y, z, width, depth, height, colour)."""
    rows = [[b.x, b.y, b.z, b.w, b.d, b.h_plates, b.color] for b in bricks]
    return np.asarray(rows, np.int32).reshape(-1, 7)


def _golden_build(model: str) -> tuple[BuildOptions, Stock | None]:
    """The options and the unused stock of a golden build, read from its command line as the build reads it."""
    fixtures_dir = support.PUBLIC_FIXTURES_DIR
    case = next(case for case in test_golden_builds.load_cases(fixtures_dir) if case["name"] == model)
    arguments = cli.build_argument_parser().parse_args(test_golden_builds.resolve_arguments(case, fixtures_dir, "-"))
    options = cli.options_from_arguments(arguments)
    with contextlib.redirect_stdout(io.StringIO()):
        return options, cli.load_stock(arguments.stock, options.base)


def _captured_input(cells: PackingCells, options: BuildOptions, stock: Stock | None) -> _RepairInput:
    """Run optimize_brick_placement up to its call of tie_repair.repair and return that call's input."""
    captured: list[_RepairInput] = []
    figure, _ = pack_figure(cells, options, stock.fork() if stock is not None else None)

    def capture(
        target: tie_repair.RepairTarget,
        bricks: Sequence[PlacedBrick],
        repair_options: RepairOptions,
        repair_stock: Stock | None,
        **_: object,
    ) -> None:
        ledger = repair_stock.fork() if repair_stock is not None else None
        captured.append(_RepairInput(target, list(bricks), repair_options, ledger, len(figure.bricks)))
        raise _CapturedCallError

    with (
        mock.patch.object(tie_repair, "repair", capture),
        contextlib.redirect_stdout(io.StringIO()),
        contextlib.suppress(_CapturedCallError),
    ):
        placement.optimize_brick_placement(cells, options, stock)
    repair_input = captured[0]
    if repair_input.bricks[: repair_input.figure_count] != figure.bricks:
        raise AssertionError("the figure pieces repair gets are not the figure packing's")
    if not np.array_equal(repair_input.target.grid, cells.grid):
        raise AssertionError("the stand changed the grid: store it in the case")
    return repair_input


def _run_repair(
    repair_input: _RepairInput, options: RepairOptions, stock: Stock | None
) -> tuple[list[PlacedBrick], NDArray[np.bool_], tie_repair._RepairReport]:
    """Run repair (its console lines dropped) and keep the report it would print: counts, dropped pieces, scores."""
    reports: list[tie_repair._RepairReport] = []

    def keep(_asm: object, report: tie_repair._RepairReport, *_: object) -> None:
        reports.append(report)

    with mock.patch.object(tie_repair, "_print_report", keep), contextlib.redirect_stdout(io.StringIO()):
        bricks, grid = tie_repair.repair(repair_input.target, repair_input.bricks, options, stock, verbose=True)
    return bricks, grid, reports[0]


def repaired_grid(
    grid: NDArray[np.bool_], bricks: Sequence[PlacedBrick], dropped: Sequence[PlacedBrick]
) -> NDArray[np.bool_]:
    """The input grid without the cells of the dropped pieces and with the cells of the pieces after repair."""
    repaired = grid.copy()
    for value, pieces in ((False, dropped), (True, bricks)):
        for b in pieces:
            repaired[b.z : b.z + b.h_plates, b.y : b.y + b.d, b.x : b.x + b.w] = value
    return repaired


def _repair_record(inputs: dict[str, object], repair_input: _RepairInput) -> FixtureRecord:
    """Repair the input with Python and record the result."""
    stock = repair_input.stock.fork() if repair_input.stock is not None else None
    if stock is not None:
        inputs = {**inputs, "stock_file": PUBLIC_STOCK_NAME, "used": ledger_rows(stock.used)}
    bricks, grid, report = _run_repair(repair_input, repair_input.options, stock)
    stats = report.stats
    if not np.array_equal(grid, repaired_grid(repair_input.target.grid, bricks, report.dropped)):
        raise AssertionError("the grid after repair is not the input grid minus the dropped pieces plus the pieces")
    output = _RepairOutput(
        piece_rows(bricks),
        [stats["tie"], stats["grow"], stats["recolored"], stats["retile"]],
        piece_rows(report.dropped),
        report.merged,
        list(report.before),
        list(report.after),
    )
    after: dict[str, object] = {} if stock is None else {"used": ledger_rows(stock.used)}
    return FixtureRecord(REPAIR_FUNCTION, inputs, after, output)


def _switched(repair_input: _RepairInput, *, hang_min: int | None = None, ties: bool = True) -> _RepairInput:
    """The input with its hang_min (when given) and its ties switch changed."""
    options = repair_input.options
    if hang_min is not None:
        options = dataclasses.replace(options, tie_min_hanging_pieces=hang_min)
    return repair_input._replace(options=dataclasses.replace(options, tie_repair=ties and options.tie_repair))


def _with_stock(repair_input: _RepairInput, public_stock: Stock) -> _RepairInput:
    """The input with its stock switched: none, or the public stock counting the input's pieces."""
    if repair_input.stock is not None:
        return repair_input._replace(stock=None)
    return repair_input._replace(stock=public_stock.recount(repair_input.bricks))


def _retile_box(repair_input: _RepairInput) -> tuple[int, int, int, int, int, int]:
    """A box over the upper part of the figure and its left half: (z0, z1, y0, y1, x0, x1) in the grid."""
    layers, rows, columns = repair_input.target.grid.shape
    return (repair_input.target.base_layers + RETILE_BOX_LAYERS, layers, 0, rows, 0, columns // 2)


def _figure_only(repair_input: _RepairInput) -> _RepairInput:
    """The figure pieces alone, nothing known to be visible and no fill cells (no growth)."""
    target = dataclasses.replace(repair_input.target, visible=None, fill=None)
    bricks = repair_input.bricks[: repair_input.figure_count]
    stock = repair_input.stock.recount(bricks) if repair_input.stock is not None else None
    return repair_input._replace(target=target, bricks=bricks, stock=stock)


def _variants(repair_input: _RepairInput, public_stock: Stock) -> dict[str, tuple[dict[str, object], _RepairInput]]:
    """The build's own repair and its switches, each with the inputs that differ from the build's."""
    hang_one = _switched(repair_input, hang_min=1)
    box = _retile_box(repair_input)
    stock_name = "no_stock" if repair_input.stock is not None else "stock"
    return {
        "own": ({}, repair_input),
        "hang_min_1": ({"tie_min_hanging_pieces": 1}, hang_one),
        stock_name: ({"uses_stock": repair_input.stock is None}, _with_stock(repair_input, public_stock)),
        "no_ties": ({"tie_repair": False}, _switched(repair_input, ties=False)),
        "figure_only": ({"figure_only": True}, _figure_only(repair_input)),
        "retile_box": (
            {"tie_min_hanging_pieces": 1, "retile_box": list(box)},
            hang_one._replace(target=dataclasses.replace(repair_input.target, retile_box=box)),
        ),
    }


@cache
def _golden_repair_input(golden_dir: Path, model: str) -> _RepairInput:
    """The input the golden build's repair gets (once per process)."""
    cells, _ = golden_cells(golden_dir, model)
    options, stock = _golden_build(model)
    return _captured_input(cells, options, stock)


def _golden_variant(golden_dir: Path, public_stock: Stock, model: str, number: int) -> tuple[str, FixtureRecord]:
    """The case of the model's number-th variant (the build's own repair first) as (name, record)."""
    repair_input = _golden_repair_input(golden_dir, model)
    variants = list(_variants(repair_input, public_stock).items())
    if len(variants) != VARIANT_COUNT:
        raise AssertionError(f"{len(variants)} variants, VARIANT_COUNT says {VARIANT_COUNT}")
    variant, (switches, switched_input) = variants[number]
    inputs: dict[str, object] = {"golden_case": model, "stage": PLACEMENT_STAGE, **switches}
    if not switches.get("figure_only", False):
        inputs["stand_pieces"] = piece_rows(repair_input.bricks[repair_input.figure_count :])
    return f"{model}_{variant}", _repair_record(inputs, switched_input)


def _golden_jobs(golden_dir: Path, public_stock: Stock) -> list[Job[tuple[str, FixtureRecord]]]:
    return [
        (_golden_variant, (golden_dir, public_stock, model, number))
        for model in GOLDEN_MODELS
        for number in range(VARIANT_COUNT)
    ]


def _drawn_scene(seed: int) -> PackingCells:
    """A small model drawn from a seed: filled, visible and fill cells and colours; the stand's two filled layers at
    the bottom for an odd seed."""
    random_state = np.random.RandomState(seed)
    percent = int(random_state.randint(*SCENE_FILLED_PERCENT))
    grid = random_state.randint(0, 100, size=SCENE_SHAPE) < percent
    base_layers = SCENE_BASE_LAYERS if seed % 2 else 0
    grid[:base_layers] = True
    colours = np.asarray(SCENE_COLOURS, np.uint8)[random_state.randint(0, len(SCENE_COLOURS), size=SCENE_SHAPE)]
    visible = (random_state.randint(0, 100, size=SCENE_SHAPE) < SCENE_VISIBLE_PERCENT) & grid
    fill = (random_state.randint(0, 100, size=SCENE_SHAPE) < SCENE_FILL_PERCENT) & ~grid
    return PackingCells(grid, colours, visible, fill, base_layers)


def block_scene(seed: int, side: int = BLOCK_SIDE, colours: Sequence[int] = BLOCK_COLOURS) -> PackingCells:
    """A model of overlapping rectangles drawn from a seed: BLOCKS_PER_LAYER per layer, each of one colour; every
    filled cell is visible (visible None), no fill cells, no stand."""
    random_state = np.random.RandomState(seed)
    shape = (BLOCK_LAYERS, side, side)
    grid = np.zeros(shape, np.bool_)
    colour_grid = np.full(shape, colours[0], np.uint8)
    for z in range(BLOCK_LAYERS):
        for _ in range(BLOCKS_PER_LAYER):
            depth, width = (int(value) for value in random_state.randint(*BLOCK_SIDES, size=2))
            y = int(random_state.randint(0, side - depth + 1))
            x = int(random_state.randint(0, side - width + 1))
            grid[z, y : y + depth, x : x + width] = True
            colour_grid[z, y : y + depth, x : x + width] = colours[int(random_state.randint(0, len(colours)))]
    return PackingCells(grid, colour_grid)


def _cleanup_scene(name: str, public_stock: Stock) -> tuple[str, FixtureRecord]:
    """One clean-up scene's figure pieces (default packing) repaired with the public stock, no ties and the clean-up
    allowance, as (name, record). The case stores its grid and pieces."""
    options = RepairOptions(
        tie_repair=False,
        tie_min_hanging_pieces=1,
        cleanup_small=True,
        cleanup_extra_stacks=CLEANUP_STACKS,
        cleanup_extra_seams=CLEANUP_SEAMS,
    )
    cells = block_scene(CLEANUP_SCENES[name])
    packer, _ = pack_figure(cells, BuildOptions(), None)
    bricks = list(packer.bricks)
    target = tie_repair.RepairTarget(cells.grid, None, None, 0)
    inputs: dict[str, object] = {
        "grid": cells.grid,
        "pieces": piece_rows(bricks),
        "tie_min_hanging_pieces": 1,
        "tie_repair": False,
        "cleanup_small": True,
        "cleanup_extra_stacks": CLEANUP_STACKS,
        "cleanup_extra_seams": CLEANUP_SEAMS,
    }
    stock = public_stock.recount(bricks)
    repair_input = _RepairInput(target, bricks, options, stock, len(bricks))
    return name, _repair_record(inputs, repair_input)


def _cleanup_scene_jobs(public_stock: Stock) -> list[Job[tuple[str, FixtureRecord]]]:
    return [(_cleanup_scene, (name, public_stock)) for name in CLEANUP_SCENES]


def _scene(name: str, public_stock: Stock) -> tuple[str, FixtureRecord]:
    """One drawn scene's figure pieces (default options, no stock) repaired with a hang_min, with or without the
    public stock counting the pieces, as (name, record). The case stores its cells and pieces."""
    seed, hang_min, uses_stock = SCENES[name]
    cells = _drawn_scene(seed)
    packer, _ = pack_figure(cells, BuildOptions(), None)
    bricks = list(packer.bricks)
    target = tie_repair.RepairTarget(cells.grid, cells.visible, cells.fill, cells.base_layers)
    options = RepairOptions(tie_min_hanging_pieces=hang_min)
    stock = public_stock.recount(bricks) if uses_stock else None
    inputs: dict[str, object] = {
        "grid": cells.grid,
        "visible": cells.visible,
        "fill": cells.fill,
        "base_layers": cells.base_layers,
        "pieces": piece_rows(bricks),
        "tie_min_hanging_pieces": hang_min,
    }
    return name, _repair_record(inputs, _RepairInput(target, bricks, options, stock, len(bricks)))


def _scene_jobs(public_stock: Stock) -> list[Job[tuple[str, FixtureRecord]]]:
    return [(_scene, (name, public_stock)) for name in SCENES]


def _drawn_region(random_state: np.random.RandomState, cell_count: int) -> list[tuple[int, int]]:
    """A connected region of studs grown from (0, 0) by seeded steps, as a list (x, y) in growth order."""
    region = [(0, 0)]
    while len(region) < cell_count:
        x, y = region[int(random_state.randint(0, len(region)))]
        dx, dy = ((1, 0), (-1, 0), (0, 1), (0, -1))[int(random_state.randint(0, 4))]
        if (x + dx, y + dy) not in region and x + dx >= 0 and y + dy >= 0:
            region.append((x + dx, y + dy))
    return region


def _tiling_cases(public_stock: Stock) -> dict[str, FixtureRecord]:
    """sample_tilings of drawn regions, with the standard sizes and with the stock's sizes."""
    random_state = np.random.RandomState(TILING_SEED)
    cases: dict[str, FixtureRecord] = {}
    for cell_count in TILING_CELLS:
        region = _drawn_region(random_state, cell_count)
        for sizes_name, sizes in (("standard", SIZES), ("stock", public_stock.sizes_with(SIZES))):
            tilings = sample_tilings(set(region), sizes, TILINGS_WANTED)
            rows = [[number, *rect] for number, tiling in enumerate(tilings) for rect in tiling]
            inputs: dict[str, object] = {"cells": np.asarray(region, np.int32).reshape(-1, 2)}
            if sizes_name == "stock":
                inputs["stock_file"] = PUBLIC_STOCK_NAME
            output = np.asarray(rows, np.int32).reshape(-1, 5)
            cases[f"tilings_{cell_count}_{sizes_name}"] = FixtureRecord(TILINGS_FUNCTION, inputs, {}, output)
    return cases


def _set_order_record(segments: list[list[Any]], to_key: Callable[[Any], Any]) -> FixtureRecord:
    """The order of each drawn set and of its copy set(frozenset(...)), segments one after the other."""
    values = [value for segment in segments for value in segment]
    order: list[Any] = []
    copy_order: list[Any] = []
    for segment in segments:
        frozen = frozenset(to_key(value) for value in segment)
        order += list(frozen)
        copy_order += list(set(frozen))
    lengths = np.asarray([len(segment) for segment in segments], np.int32)
    inputs = {"values": np.asarray(values, np.int64), "lengths": lengths}
    output = _SetOrder(np.asarray(order, np.int64), np.asarray(copy_order, np.int64))
    return FixtureRecord(SET_ORDER_FUNCTION, inputs, {}, output)


def _set_cases() -> dict[str, FixtureRecord]:
    """Sets of ints (piece numbers, small and wide ranges, negative ones) and of pairs (studs, piece pairs)."""
    random_state = np.random.RandomState(SET_SEED)
    wide = 1 << 62
    int_segments = [random_state.randint(0, max(2, 2 * size), size).tolist() for size in SET_SIZES]
    int_segments += [random_state.randint(-wide, wide, size, dtype=np.int64).tolist() for size in SET_SIZES[:9]]
    pair_segments = [random_state.randint(0, 64, (size, 2)).tolist() for size in SET_SIZES]
    pair_segments += [random_state.randint(-wide, wide, (size, 2), dtype=np.int64).tolist() for size in SET_SIZES[:9]]
    return {
        "set_order_ints": _set_order_record(int_segments, int),
        "set_order_pairs": _set_order_record(pair_segments, tuple),
    }


def cases(golden_dir: Path, public_stock: Stock) -> dict[str, FixtureRecord]:
    """Every case by name. golden_dir holds the golden packs (robot, frog, bear). The repairs are built in parallel."""
    repairs = run_jobs(
        _golden_jobs(golden_dir, public_stock) + _scene_jobs(public_stock) + _cleanup_scene_jobs(public_stock)
    )
    return dict(repairs) | _tiling_cases(public_stock) | _set_cases()


def write_tie_repair_fixtures(parity_data_dir: Path, golden_dir: Path, public_stock: Stock) -> Path:
    """Write parity_data_dir/tie_repair/ (which must not exist yet) from the golden packs in golden_dir; returns that
    folder."""
    return write_records(parity_data_dir / TIE_REPAIR_FOLDER_NAME, cases(golden_dir, public_stock))
