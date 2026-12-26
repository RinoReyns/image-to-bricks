"""Parity fixtures of the chained C++ packing (Gate P5): the whole of image_to_bricks/packing/placement.py
`optimize_brick_placement` (figure packing, the stand, tie repair and clean-up, anchoring, merging, L pieces) and
then accents.py `apply_accents`, for the option sets of the Python refactor's diff scripts (`run_diff.py`,
`run_diff_extra.py`; robot.glb and stock.csv of tests/fixtures/public).

The C++ test chains every step on its own output: it packs the figure from the case's cells, adds the stand's pieces
(the stand is P6: Python's pieces are stored) and runs the passes and the accents. A case stores what the C++ test
cannot compute: the cells `optimize_brick_placement` got (grid, colours, visible and fill cells, stand layers), the
settings that differ from `BuildOptions()` (`options`, in the JSON form of stage_encoding.py), the stand's pieces, the
stand's layers of the grid where the stand changed them (`stand_grid`, the layered base) and `stock_file` for a build
with --stock. The output is the pieces after the accents (rows x, y, z, width, depth, height, colour, notch), before
the base fill from spare pieces (a case with --base-fill-colors also stores the base layers' pieces and the ledger after
the fill, in "inputs_after"); the model grid is not stored, because it is exactly the cells of the pieces
(checked here); "inputs_after" holds the stock ledger then (`used`, `l_used`). The three golden
builds need no case: the C++ test reads their cells and settings from the golden packs and the stand's pieces from the
tie_repair pack.

Each case of `cpp/tests/parity_data/packing_chain/cases.json` is in the stage-file form of stage_encoding.py; every
value is an integer, so the fixtures are the same on every platform. make_stage_fixtures.py writes them, so `--check`
finds stale ones."""

import contextlib
import dataclasses
import io
import tempfile
from collections.abc import Iterable, Mapping, Sequence
from pathlib import Path
from typing import Any, NamedTuple
from unittest import mock

import numpy as np
import support
from numpy.typing import NDArray
from parity.l_accent_scenes import _l_ledger_rows, piece_rows_with_notch
from parity.layer_packer_fixtures import PUBLIC_STOCK_NAME, ledger_rows
from parity.parallel_jobs import Job, run_jobs
from parity.placement_fixtures import FixtureRecord, pack_figure, write_records
from parity.tie_repair_fixtures import piece_rows

from image_to_bricks import cli, pipeline
from image_to_bricks.base import base_pieces
from image_to_bricks.model import LegoModel, PlacedBrick, owner_grid
from image_to_bricks.options import BaseOptions, BuildOptions
from image_to_bricks.packing import placement
from image_to_bricks.packing.placement import PackingCells
from image_to_bricks.stock import Stock

PACKING_CHAIN_FOLDER_NAME = "packing_chain"
CHAIN_FUNCTION = "image_to_bricks.packing.placement.optimize_brick_placement, then accents.apply_accents"
FIXTURES_PLACEHOLDER = "{fixtures}"
ROBOT = [f"{FIXTURES_PLACEHOLDER}/robot.glb", "--rotate-x", "90", "--target-studs", "12", "--no-views"]
STOCK = ["--stock", f"{FIXTURES_PLACEHOLDER}/{PUBLIC_STOCK_NAME}"]
LAYOUT_PLACEHOLDER = "{layout}"
LAYOUT_NAME = "hand_built_base.csv"  # the layout's file name in the build folder, kept as the case's layout_path
# A hand-built base for the robot (--base-layout): two layers whose seams cross; written for the build only.
HAND_BUILT_LAYOUT = """layer,x,y,width,depth,color
1,0,0,6,10,Dark Bluish Gray
1,6,0,6,10,Dark Bluish Gray
2,0,0,12,4,Green
2,0,4,12,6,Green
"""
# The option sets of run_diff.py and run_diff_extra.py (private notes, step 7 of the Python refactor) and one with a
# hand-built base, by case name.
OPTION_SETS: dict[str, list[str]] = {
    "shape_colour_extras": [
        *ROBOT,
        *("--voxel-supersample", "3", "--voxel-box", "0:20,0:12,0:12", "--voxel-box-threshold", "0.02"),
        *("--carve-gap", "0.3", "0.6", "--carve-color", "Black", "--prop-box", "0:6,0:12,0:12", "--prop-size", "2"),
        *("--prop-color", "Red", "--drop-box", "10:11,0:3,0:3", "--thicken-sheet-box", "0:30,0:12,0:12"),
        *("--sheet-dir", "down", "--missing-rgb", "192,196,205", "--max-colors", "5", "--color-groups", "8"),
        *("--smooth-iters", "3", "--absorb-min-region", "5", "--trim-colors", "Red", "--trim-min-fraction", "0.2"),
        *("--trim-snap", "3", "--trim-snap-similarity", "0.5", "--front", "down"),
    ],
    "base_repair_extras": [
        *ROBOT,
        *("--hollow", "--shell", "2", "--base", "4", "--base-bricks", "1", "--base-shape", "rounded"),
        *("--base-radius", "2", "--base-from-layers", "2", "--base-zone", "Dark Azure=pond:right:18"),
        *("--base-seed", "3", "--base-strict", *STOCK, "--tie-drop", "3", "--tie-min-hang", "4"),
        *("--retile-box", "0:30,0:15,0:15", "--retile-reach", "2", "--retile-drop", "0", "--harmonize"),
        *("--min-tip-angle", "12", "--thicken-box", "0:40,0:12,0:12", "--accent", "5:20,0:12,0:12=Black:1x2:test"),
        *("--boxes-for-studs", "14", "--l-skip-box", "0:5,0:12,0:12", "--use-l-pieces", "--cleanup-small"),
    ],
    "switches_off": [
        *ROBOT,
        *("--no-ties", "--no-retile", "--base", "3", "--base-margin", "4", "--colors", "Red,Blue,Black,White,Yellow"),
        *("--color-alias", "Yellow=Orange", "--debug", "--pdf", "--no-layer-below", "--paint", "20:21,0:2,5:7=White"),
    ],
    "anchor_merge_zones": [
        *ROBOT,
        *("--hollow", "--base", "3", "--base-shape", "rounded", "--base-zone", "Dark Azure=pond:left:15"),
        *("--base-zone", "Reddish Brown=path:down:3", "--base-seed", "7", *STOCK, "--anchor-floating", "2"),
        *("--merge-plates", "--cleanup-small"),
    ],
    "layered_sparse_fill": [
        *ROBOT,
        *("--hollow", "--base", "4", "--base-hidden-layers", "2", "--base-sparse-layers", "1", "--base-tie-every"),
        *("3", "--base-max-plate", "8x6", *STOCK, "--base-fill-colors", "Green,Tan"),
    ],
    "plates_fill": [*ROBOT, "--base", "3", *STOCK, "--base-fill-colors", "Green", "--base-margin", "3"],
    "prefer_bricks_stock": [*ROBOT, "--prefer-bricks", "--strict-hidden", "--base", "2", *STOCK, "--cleanup-small"],
    "anchor1_no_base": [*ROBOT, "--anchor-floating", "1", "--merge-plates"],
    # Not a diff script's: the hand-built base (P6.4 runs its tip angle), with the automatic margin.
    "hand_built_base": [*ROBOT, "--base", "2", "--base-layout", LAYOUT_PLACEHOLDER, *STOCK, "--use-l-pieces"],
}


class _Captured(NamedTuple):
    """What a build handed optimize_brick_placement, the stand it packed, and its pieces and ledger after the
    accents."""

    cells: PackingCells
    options: BuildOptions
    stand: list[PlacedBrick]
    stand_grid: NDArray[np.bool_]
    stand_ledger: Stock | None
    pieces: list[PlacedBrick]
    grid: NDArray[np.bool_]
    stock: Stock | None
    filled_pieces: list[PlacedBrick] | None = None
    filled_stock: Stock | None = None


class OptionChanges(tuple[tuple[str, object], ...]):
    """Settings by name that differ from the defaults: written as a JSON object like a dataclass (stage_encoding.py
    writes a tuple with `_asdict` by its fields), where a dict would become {"pairs": ...}."""

    def __new__(cls, values: Mapping[str, object] | Iterable[tuple[str, object]]) -> "OptionChanges":
        """The changes from a mapping or from (name, value) pairs (what pickle hands back)."""
        return super().__new__(cls, tuple(dict(values).items()))

    def _asdict(self) -> dict[str, object]:
        return dict(self)


def _changed_fields(value: object, default: object) -> OptionChanges:
    """The fields of the options dataclass `value` that differ from `default`; a group (a nested dataclass of the same
    type) holds only its changed fields."""
    if not dataclasses.is_dataclass(value) or isinstance(value, type):
        raise TypeError(f"options must be a dataclass instance, not {type(value).__name__}")
    changed: dict[str, object] = {}
    for field in dataclasses.fields(value):
        own, base = getattr(value, field.name), getattr(default, field.name)
        if dataclasses.is_dataclass(own) and type(own) is type(base):
            inner = _changed_fields(own, base)
            if inner:
                changed[field.name] = inner
        elif own != base:
            changed[field.name] = own
    return OptionChanges(changed)


def changed_options(options: BuildOptions) -> OptionChanges:
    """The settings that differ from BuildOptions(), by group."""
    return _changed_fields(options, BuildOptions())


def _replaced(value: str, replacements: Mapping[str, str]) -> str:
    """value with every placeholder replaced."""
    for placeholder, text in replacements.items():
        value = value.replace(placeholder, text)
    return value


def _build(argv: Sequence[str]) -> _Captured:
    """Build robot.glb with the command line `argv` (FIXTURES_PLACEHOLDER = the public fixtures) through the
    package's command line, the build's outputs left out; returns what optimize_brick_placement got and made."""
    captured: dict[str, Any] = {}
    optimize, pack_stand = placement.optimize_brick_placement, placement._pack_stand
    fill_base = base_pieces.fill_base_from_spare_pieces

    def optimizing(cells: PackingCells, options: BuildOptions, stock: Stock | None) -> LegoModel:
        visible, fill = cells.visible, cells.fill
        copied = PackingCells(
            np.copy(cells.grid),
            np.copy(cells.colours),
            np.copy(visible) if visible is not None else None,
            np.copy(fill) if fill is not None else None,
            cells.base_layers,
        )
        captured.update(cells=copied, options=options)
        return optimize(cells, options, stock)

    def packing_stand(packer: placement._Packer, base: BaseOptions) -> tuple[NDArray[np.bool_], list[PlacedBrick], int]:
        first = len(packer.bricks)
        result = pack_stand(packer, base)
        ledger = packer.stock.fork() if packer.stock is not None else None
        captured.update(stand=list(packer.bricks[first:]), stand_grid=np.copy(result[0]), stand_ledger=ledger)
        return result

    def keeping_pieces(model: LegoModel, *_: object) -> None:
        captured.setdefault("pieces", list(model.bricks))
        captured.setdefault("grid", np.copy(model.grid))

    def filling(model: LegoModel, base_layers: int, base: BaseOptions, stock: Stock) -> None:
        keeping_pieces(model)
        captured["stock"] = stock.fork()
        fill_base(model, base_layers, base, stock)
        captured.update(filled_pieces=list(model.bricks), filled_stock=stock.fork())

    def build_without_outputs(
        build_input: pipeline.BuildInput, outdir: str, options: BuildOptions, stock: Stock | None, **_: object
    ) -> None:
        model = pipeline.build_model(build_input, outdir, options=options, stock=stock)
        keeping_pieces(model)
        captured.setdefault("stock", stock)

    with tempfile.TemporaryDirectory(prefix="packing_chain_") as outdir:
        layout_path = Path(outdir) / LAYOUT_NAME
        layout_path.write_text(HAND_BUILT_LAYOUT, encoding="utf-8")
        replacements = {FIXTURES_PLACEHOLDER: support.PUBLIC_FIXTURES_DIR, LAYOUT_PLACEHOLDER: str(layout_path)}
        arguments = [_replaced(value, replacements) for value in argv]
        with (
            mock.patch.object(pipeline, "optimize_brick_placement", optimizing),
            mock.patch.object(placement, "_pack_stand", packing_stand),
            mock.patch.object(pipeline, "fill_base_from_spare_pieces", filling),
            support.module_settings(cli, run_pipeline=build_without_outputs),
            contextlib.redirect_stdout(io.StringIO()),
        ):
            cli.main([*arguments, "--outdir", outdir, "--no-log"])
    options: BuildOptions = captured["options"]
    if options.base.layout_path:  # the build folder's name changes from run to run
        captured["options"] = dataclasses.replace(
            options, base=dataclasses.replace(options.base, layout_path=LAYOUT_NAME)
        )
    return _Captured(**captured)


def _check_stand_ledger(captured: _Captured, public_stock: Stock) -> None:
    """Fail unless the figure packed from the public stock, plus the stand's pieces placed as they are, gives the
    ledger the passes start from: the C++ test computes that ledger instead of reading it."""
    stock = public_stock.fork()
    with contextlib.redirect_stdout(io.StringIO()):
        packer, _ = pack_figure(captured.cells, captured.options, stock)
    packer.place_pieces(captured.stand)
    if captured.stand_ledger is None or stock.used != captured.stand_ledger.used:
        raise AssertionError("the figure and the stand's pieces do not give the ledger the passes start from")


def _check_grid_is_the_pieces(captured: _Captured) -> None:
    """Fail unless the model grid is exactly the cells of the pieces: the C++ test checks its grid so instead of
    reading Python's."""
    layers, rows, columns = captured.grid.shape
    if not np.array_equal(owner_grid(captured.pieces, (layers, rows, columns)) >= 0, captured.grid):
        raise AssertionError("the model grid is not the cells of the pieces")


def _stand_grid_input(captured: _Captured) -> dict[str, object]:
    """The stand's layers of the grid after the stand, when the stand changed them (else nothing)."""
    if np.array_equal(captured.stand_grid, captured.cells.grid):
        return {}
    layers = captured.cells.base_layers
    if not np.array_equal(captured.stand_grid[layers:], captured.cells.grid[layers:]):
        raise AssertionError("the stand changed the figure's cells")
    return {"stand_grid": captured.stand_grid[:layers]}


def _chain_case(name: str, public_stock: Stock) -> tuple[str, FixtureRecord]:
    """Build the option set `name` and record what the C++ chain needs and must give, as (name, record)."""
    captured = _build(OPTION_SETS[name])
    _check_grid_is_the_pieces(captured)
    cells = captured.cells
    if cells.visible is None or cells.fill is None:
        raise AssertionError("a build hands optimize_brick_placement visible and fill cells")
    inputs: dict[str, object] = {
        "grid": cells.grid,
        "colours": cells.colours.astype(np.uint8),
        "visible": cells.visible,
        "fill": cells.fill,
    }
    if cells.base_layers:
        inputs |= {"base_layers": cells.base_layers, "stand_pieces": piece_rows(captured.stand)}
    inputs |= _stand_grid_input(captured) | {"options": changed_options(captured.options)}
    after: dict[str, object] = {}
    if captured.stock is not None:
        if captured.stock.have != public_stock.have:
            raise AssertionError("the build's stock is not the public stock")
        _check_stand_ledger(captured, public_stock)
        inputs["stock_file"] = PUBLIC_STOCK_NAME
        after = {"used": ledger_rows(captured.stock.used), "l_used": _l_ledger_rows(captured.stock.l_used)}
        if captured.filled_pieces is not None and captured.filled_stock is not None:
            base_pieces_after = [piece for piece in captured.filled_pieces if piece.z < cells.base_layers]
            after |= {
                "filled_base": piece_rows(base_pieces_after),
                "used_filled": ledger_rows(captured.filled_stock.used),
            }
    return name, FixtureRecord(CHAIN_FUNCTION, inputs, after, piece_rows_with_notch(captured.pieces))


def cases(public_stock: Stock) -> dict[str, FixtureRecord]:
    """Every case by name, built in parallel (parallel_jobs.py)."""
    jobs: list[Job[tuple[str, FixtureRecord]]] = [(_chain_case, (name, public_stock)) for name in OPTION_SETS]
    return dict(run_jobs(jobs))


def write_packing_chain_fixtures(parity_data_dir: Path, public_stock: Stock) -> Path:
    """Write parity_data_dir/packing_chain/ (which must not exist yet); returns that folder."""
    return write_records(parity_data_dir / PACKING_CHAIN_FOLDER_NAME, cases(public_stock))
