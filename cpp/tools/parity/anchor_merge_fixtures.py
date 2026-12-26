"""Parity fixtures of the C++ re-tiling passes after tie repair (`itb::packing::anchor_floating` and
`merge_neighbour_plates`, P5.4): what image_to_bricks/packing/placement.py `_anchor_floating` (anchor_floating.py) and
then `_merge_plates` (merge_plates.py) make of the pieces after tie repair, and the order of the sizes the anchoring
tries (a CPython set of size pairs).

A golden case names a repair case of the tie_repair pack (`repair_case`): the C++ test takes Python's pieces after that
repair, its grid (the tie_repair test's `repaired_grid`), the golden pack's visible cells (none for `figure_only`), its
hang_min and its stock ledger after repair, and runs both passes as the build runs them (robot and bear:
--anchor-floating 2 --merge-plates; frog, which runs neither, gets both switched on). `anchor_floating` 1 is stored
only where it differs from 2. A block scene (tie_repair_fixtures.block_scene) stores its grid and the figure pieces of
the default packing; it is one where a Python mutant of a detail the golden models never meet changes the result
(SCENES); all its filled cells are visible (visible None).

Each case of `cpp/tests/parity_data/anchor_merge/cases.json` is in the stage-file form of stage_encoding.py. Pieces are
int32 rows (x, y, z, width, depth, height, colour); a ledger is rows (height, long side, short side, colour, count);
counts are (floating before, floating after, re-tilings) and (pieces before, pieces after, merges). The merge pass
starts from Python's pieces after the anchoring. Every value is an integer. make_stage_fixtures.py writes them after
the tie_repair pack, so `--check` finds stale ones."""

import contextlib
import dataclasses
import io
from collections import Counter
from collections.abc import Sequence
from pathlib import Path
from typing import Any, NamedTuple
from unittest import mock

import numpy as np
from numpy.typing import NDArray
from parity.layer_packer_fixtures import GOLDEN_MODELS, PUBLIC_STOCK_NAME, ledger_rows
from parity.parallel_jobs import Job, run_jobs
from parity.placement_fixtures import FixtureRecord, golden_cells, pack_figure, write_records
from parity.stage_encoding import read_fixture_array, read_stage_record
from parity.tie_repair_fixtures import (
    REPAIR_FUNCTION,
    TIE_REPAIR_FOLDER_NAME,
    _golden_build,
    block_scene,
    piece_rows,
    repaired_grid,
)

from image_to_bricks.model import PlacedBrick
from image_to_bricks.options import BuildOptions
from image_to_bricks.packing import anchor_floating, merge_plates, placement
from image_to_bricks.packing.assembly import SIZES
from image_to_bricks.packing.placement import PassContext
from image_to_bricks.packing.retile_setting import RetileSetting
from image_to_bricks.stock import PieceKey, Stock

ANCHOR_MERGE_FOLDER_NAME = "anchor_merge"
PASSES_FUNCTION = "image_to_bricks.packing.placement._anchor_floating, then _merge_plates"
SIZES_FUNCTION = "sorted(set(sizes) | set(ANCHOR_EXTRA_SIZES), key=-area) of anchor_floating_pieces"
SPLITS_BRICKS = placement.ANCHOR_SPLITS_BRICKS_MODE  # --anchor-floating of a case that does not set it
PLATES_ONLY = 1  # --anchor-floating 1: plate neighbours only
PLATES_ONLY_VARIANT = "plates_only"  # the own case of a model with PLATES_ONLY
REPAIR_VARIANTS = ("own", "hang_min_1", "no_ties", "figure_only", "retile_box")  # tie_repair cases of every model
STOCK_VARIANTS = {"robot": "no_stock", "frog": "no_stock", "bear": "stock"}  # the stock switch of each model
WIDE_SIDE = 12  # rows and columns of a wide block scene
WIDE_COLOURS = (1,)  # its one colour


class Scene(NamedTuple):
    """A block scene (tie_repair_fixtures.block_scene) and how the passes run on it."""

    seed: int
    hang_min: int
    uses_stock: bool = False  # the public stock counts the pieces
    is_wide: bool = False  # WIDE_SIDE studs and one colour


# Block scenes where a detail of the passes decides the result (the golden models never meet one).
SCENES = {
    "blocks_4_stock": Scene(4, 1, uses_stock=True),  # a re-tiling takes its new pieces after giving the old ones back
    "blocks_6": Scene(6, 2),  # the best tiling is found after the 20th
    "blocks_11": Scene(11, 1),  # a region of exactly ANCHOR_MAX_REGION_CELLS studs
    "blocks_18": Scene(18, 1),  # tilings of as many pieces: the fewer 1x1 wins
    "blocks_30": Scene(30, 2),  # a merge the stability score refuses
    "wide_116": Scene(116, 2, is_wide=True),  # a region one stud above ANCHOR_MAX_REGION_CELLS
}


class _PassesOutput(NamedTuple):
    """The pieces and counts after the anchoring, then after the merging."""

    anchored: NDArray[np.int32]
    anchor_counts: list[int]
    merged: NDArray[np.int32]
    merge_counts: list[int]


class _PassInput(NamedTuple):
    """What the passes get: their context, the pieces and --anchor-floating."""

    context: PassContext
    bricks: list[PlacedBrick]
    mode: int


class _StoppedError(Exception):
    """Raised by a stand-in to stop optimize_brick_placement once the merge pass has run."""


def _pieces_of(rows: NDArray[Any]) -> list[PlacedBrick]:
    """Pieces from rows (x, y, z, width, depth, height, colour)."""
    return [PlacedBrick(*(int(value) for value in row)) for row in np.asarray(rows).reshape(-1, 7).tolist()]


def _ledger(rows: NDArray[Any]) -> Counter[PieceKey]:
    """A ledger from rows (height, long side, short side, colour, count), in row order."""
    ledger: Counter[PieceKey] = Counter()
    for height, long_side, short_side, colour, count in np.asarray(rows).reshape(-1, 5).tolist():
        ledger[(int(height), int(long_side), int(short_side), int(colour))] = int(count)
    return ledger


def _run_passes(pass_input: _PassInput) -> tuple[list[PlacedBrick], _PassesOutput]:
    """Both passes as optimize_brick_placement runs them (console lines dropped), with the counts they print."""
    counts: dict[str, list[int]] = {}
    run_anchoring, run_merging = anchor_floating.anchor_floating_pieces, merge_plates.merge_plates

    def anchoring(
        pieces: list[PlacedBrick], setting: RetileSetting, max_neighbour_plates: int = 1
    ) -> tuple[list[PlacedBrick], anchor_floating.AnchorResult]:
        bricks, result = run_anchoring(pieces, setting, max_neighbour_plates)
        counts["anchor"] = [result.floating_before, result.floating_after, result.retilings]
        return bricks, result

    def merging(
        pieces: list[PlacedBrick],
        setting: RetileSetting,
        visible: NDArray[np.bool_] | None = None,
        first_layer: int = 0,
    ) -> tuple[list[PlacedBrick], merge_plates.MergeResult]:
        bricks, result = run_merging(pieces, setting, visible, first_layer)
        counts["merge"] = [result.pieces_before, result.pieces_after, result.merges]
        return bricks, result

    with (
        mock.patch.object(anchor_floating, "anchor_floating_pieces", anchoring),
        mock.patch.object(merge_plates, "merge_plates", merging),
        contextlib.redirect_stdout(io.StringIO()),
    ):
        anchored = placement._anchor_floating(pass_input.bricks, pass_input.context, pass_input.mode)
        merged = placement._merge_plates(anchored, pass_input.context)
    return merged, _PassesOutput(piece_rows(anchored), counts["anchor"], piece_rows(merged), counts["merge"])


def _passes_record(inputs: dict[str, object], pass_input: _PassInput) -> FixtureRecord:
    """Run both passes with Python and record their pieces, counts and the ledger after them."""
    stock = pass_input.context.stock
    _, output = _run_passes(pass_input)
    after: dict[str, object] = {} if stock is None else {"used": ledger_rows(stock.used)}
    return FixtureRecord(PASSES_FUNCTION, inputs, after, output)


def _repair_record(golden_dir: Path, name: str) -> dict[str, Any]:
    """A repair case of the tie_repair pack."""
    record: dict[str, Any] = read_stage_record(golden_dir / TIE_REPAIR_FOLDER_NAME, name)
    if record["function"] != REPAIR_FUNCTION:
        raise AssertionError(f"{name} is not a repair case")
    return record


def _golden_input(golden_dir: Path, model: str, variant: str, public_stock: Stock) -> _PassInput:
    """The passes' input after the repair case `<model>_<variant>`: Python's pieces after that repair and its ledger."""
    folder = golden_dir / TIE_REPAIR_FOLDER_NAME
    record = _repair_record(golden_dir, f"{model}_{variant}")
    inputs, output = record["inputs"], record["output"]
    cells, _ = golden_cells(golden_dir, model)
    options, _ = _golden_build(model)
    bricks = _pieces_of(read_fixture_array(folder, output["pieces"]))
    dropped = _pieces_of(read_fixture_array(folder, output["dropped"]))
    stock = None
    if "stock_file" in inputs:
        stock = public_stock.fork()
        stock.used = _ledger(read_fixture_array(folder, record["inputs_after"]["used"]))
    hang_min = int(inputs.get("tie_min_hanging_pieces", options.repair.tie_min_hanging_pieces))
    visible = None if inputs.get("figure_only", False) else cells.visible
    grid = repaired_grid(cells.grid, bricks, dropped)
    context = PassContext(grid, visible, cells.base_layers, hang_min, stock)
    return _PassInput(context, bricks, options.packing.anchor_floating or SPLITS_BRICKS)


def _check_build_chain(golden_dir: Path, model: str, pass_input: _PassInput) -> None:
    """Fail unless the build hands the passes the pieces and ledger of the `own` repair case, and the merge pass gives
    what the build's merge pass gives (robot and bear run both passes)."""
    cells, _ = golden_cells(golden_dir, model)
    options, stock = _golden_build(model)
    captured: list[tuple[list[PlacedBrick], Counter[PieceKey] | None]] = []
    run_anchoring, run_merging = anchor_floating.anchor_floating_pieces, merge_plates.merge_plates

    def anchoring(
        bricks: list[PlacedBrick], setting: RetileSetting, max_neighbour_plates: int = 1
    ) -> tuple[list[PlacedBrick], anchor_floating.AnchorResult]:
        ledger = Counter(setting.stock.used) if setting.stock is not None else None
        captured.append((list(bricks), ledger))
        return run_anchoring(bricks, setting, max_neighbour_plates)

    def merging(
        bricks: list[PlacedBrick],
        setting: RetileSetting,
        visible: NDArray[np.bool_] | None = None,
        first_layer: int = 0,
    ) -> None:
        captured.append((run_merging(bricks, setting, visible, first_layer)[0], None))
        raise _StoppedError

    with (
        mock.patch.object(anchor_floating, "anchor_floating_pieces", anchoring),
        mock.patch.object(merge_plates, "merge_plates", merging),
        contextlib.redirect_stdout(io.StringIO()),
        contextlib.suppress(_StoppedError),
    ):
        placement.optimize_brick_placement(cells, options, stock)
    (anchor_input, ledger), (merge_output, _) = captured
    stored_ledger = pass_input.context.stock.used if pass_input.context.stock is not None else None
    is_same_ledger = list((ledger or Counter()).items()) == list((stored_ledger or Counter()).items())
    if anchor_input != pass_input.bricks or not is_same_ledger:
        raise AssertionError(f"{model}: the build's anchoring input is not the own repair case's output")
    context = dataclasses.replace(pass_input.context, stock=_forked(stored_ledger, pass_input))
    merged, _ = _run_passes(pass_input._replace(context=context))
    if merged != merge_output:
        raise AssertionError(f"{model}: the build's merge output differs")


def _forked(ledger: Counter[PieceKey] | None, pass_input: _PassInput) -> Stock | None:
    """A copy of the input's stock with the given ledger."""
    stock = pass_input.context.stock
    if stock is None or ledger is None:
        return None
    copy = stock.fork()
    copy.used = Counter(ledger)
    return copy


def _golden_case(golden_dir: Path, public_stock: Stock, model: str, variant: str) -> tuple[str, FixtureRecord]:
    """The passes after the repair case `<model>_<variant>` (the build's own mode, or 1 for the variant
    "plates_only", which runs on the own case), as (name, record)."""
    if variant == PLATES_ONLY_VARIANT:
        own = _golden_input(golden_dir, model, "own", public_stock)
        record = _passes_record(
            {"repair_case": f"{model}_own", "anchor_floating": PLATES_ONLY}, own._replace(mode=PLATES_ONLY)
        )
        return f"{model}_{variant}", record
    pass_input = _golden_input(golden_dir, model, variant, public_stock)
    if variant == "own" and pass_input.mode == SPLITS_BRICKS and model != "frog":
        _check_build_chain(golden_dir, model, pass_input)
    return f"{model}_{variant}", _passes_record({"repair_case": f"{model}_{variant}"}, pass_input)


def _golden_jobs(golden_dir: Path, public_stock: Stock) -> list[Job[tuple[str, FixtureRecord]]]:
    return [
        (_golden_case, (golden_dir, public_stock, model, variant))
        for model in GOLDEN_MODELS
        for variant in (*REPAIR_VARIANTS, STOCK_VARIANTS[model], PLATES_ONLY_VARIANT)
    ]


def _scene(name: str, public_stock: Stock) -> tuple[str, FixtureRecord]:
    """The passes on the figure pieces of a block scene (default packing, no repair, every filled cell visible), with a
    hang_min, with or without the public stock counting the pieces, as (name, record). The case stores its grid and
    pieces."""
    scene = SCENES[name]
    cells = block_scene(scene.seed, WIDE_SIDE, WIDE_COLOURS) if scene.is_wide else block_scene(scene.seed)
    packer, _ = pack_figure(cells, BuildOptions(), None)
    bricks = list(packer.bricks)
    stock = public_stock.recount(bricks) if scene.uses_stock else None
    context = PassContext(cells.grid, None, 0, scene.hang_min, stock)
    inputs: dict[str, object] = {
        "grid": cells.grid,
        "pieces": piece_rows(bricks),
        "tie_min_hanging_pieces": scene.hang_min,
    }
    if stock is not None:
        inputs |= {"stock_file": PUBLIC_STOCK_NAME, "used": ledger_rows(stock.used)}
    return name, _passes_record(inputs, _PassInput(context, bricks, SPLITS_BRICKS))


def _scene_jobs(public_stock: Stock) -> list[Job[tuple[str, FixtureRecord]]]:
    return [(_scene, (name, public_stock)) for name in SCENES]


def _tried_sizes(sizes: Sequence[tuple[int, int]]) -> list[tuple[int, int]]:
    """The sizes anchor_floating_pieces hands its re-tilings for the packer's sizes: run it on a floating plate beside
    a supported one and keep the sizes its first re-tiling gets."""
    grid = np.ones((2, 1, 2), np.bool_)
    bricks = [PlacedBrick(0, 0, 0, 1, 1, 1, 1), PlacedBrick(0, 0, 1, 1, 1, 1, 1), PlacedBrick(1, 0, 1, 1, 1, 1, 1)]
    tried: list[list[tuple[int, int]]] = []

    def keep(_work: object, _index: int, _neighbour: int, retile_sizes: Sequence[tuple[int, int]]) -> bool:
        tried.append(list(retile_sizes))
        return False

    setting = RetileSetting(grid.shape, sizes, lambda _: (0,))
    with mock.patch.object(anchor_floating, "_try_retile", keep):
        anchor_floating.anchor_floating_pieces(bricks, setting)
    return tried[0]


def _sizes_cases(public_stock: Stock) -> dict[str, FixtureRecord]:
    """The sizes the anchoring tries, from the standard sizes and from the public stock's sizes."""
    cases: dict[str, FixtureRecord] = {}
    for name, sizes, inputs in (
        ("anchor_sizes_standard", SIZES, {}),
        ("anchor_sizes_stock", public_stock.sizes_with(SIZES), {"stock_file": PUBLIC_STOCK_NAME}),
    ):
        output = np.asarray(_tried_sizes(sizes), np.int32).reshape(-1, 2)
        cases[name] = FixtureRecord(SIZES_FUNCTION, dict(inputs), {}, output)
    return cases


def cases(golden_dir: Path, public_stock: Stock) -> dict[str, FixtureRecord]:
    """Every case by name. golden_dir holds the golden packs (robot, frog, bear) and the tie_repair pack."""
    passes = run_jobs(_golden_jobs(golden_dir, public_stock) + _scene_jobs(public_stock))
    return dict(passes) | _sizes_cases(public_stock)


def write_anchor_merge_fixtures(parity_data_dir: Path, golden_dir: Path, public_stock: Stock) -> Path:
    """Write parity_data_dir/anchor_merge/ (which must not exist yet) from the golden packs and the tie_repair pack in
    golden_dir; returns that folder."""
    return write_records(parity_data_dir / ANCHOR_MERGE_FOLDER_NAME, cases(golden_dir, public_stock))
