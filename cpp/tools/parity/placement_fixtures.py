"""Parity fixtures of the C++ figure packing (`itb::packing::pack_figure`, P5.2): what the first part of
image_to_bricks/packing/placement.py `optimize_brick_placement` makes of the cells it gets, before the stand and the
passes after packing: `harmonize_bands` (if on), `_packing_colours`, then `_Packer.pack_figure_bands` or, with
--prefer-bricks, `_Packer.pack_bricks_all_phases_then_plates`.

The golden cases pack the cells of robot, frog and bear (the inputs of the stage `optimize_brick_placement`) with
their own settings and the public stock where the build has one, and with one packing setting switched each
(prefer bricks, harmonize bricks, hidden cells any colour, hidden base cells any colour, with or without the stock).
A golden case names the golden pack and stage (`golden_case`, `stage`) and stock.csv (`stock_file`) instead of
copying them; the settings that differ from the stage's are the only other inputs. The synthetic cases are small
seeded grids without a base or without known visibility, and with a figure height that is not a multiple of 3; their
inputs hold only the settings that differ from BuildOptions().

Each case of `cpp/tests/parity_data/placement/cases.json` is in the stage-file form of stage_encoding.py. The output
holds the pieces, an int32 array of rows (x, y, z, width, depth, height, colour) in placing order, the counts
(bricks, plates, bridged, stacked), the lines Python prints while packing and the packing colours of the stand's
layers; "inputs_after" holds the stock's used
pieces (rows height, long side, short side, colour, count) for a case with stock. Everything is integer, so the
fixtures are the same on every platform. make_stage_fixtures.py writes them, so `--check` finds stale ones."""

import contextlib
import dataclasses
import io
from pathlib import Path
from typing import Any, NamedTuple

import numpy as np
from numpy.typing import NDArray
from parity.fixture_pack import FixturePackWriter
from parity.layer_packer_fixtures import GOLDEN_MODELS, PLACEMENT_STAGE, PUBLIC_STOCK_NAME, ledger_rows
from parity.layer_packer_scenes import BLUE, RED, WHITE, YELLOW
from parity.stage_encoding import FixtureEncoder, read_fixture_array, read_stage_record

from image_to_bricks.model import PlacedBrick
from image_to_bricks.options import BuildOptions
from image_to_bricks.packing import placement
from image_to_bricks.packing.layer_packer import harmonize_bands
from image_to_bricks.packing.placement import PackingCells
from image_to_bricks.stock import Stock

PLACEMENT_FOLDER_NAME = "placement"
FIGURE_FUNCTION = "image_to_bricks.packing.placement.optimize_brick_placement, the figure"
PACKING_SETTINGS = ("prefer_bricks", "harmonize_bricks", "hidden_any_colour")  # the PackingOptions fields read here
BASE_HIDDEN_SETTING = "base_hidden_any_colour"  # BaseOptions.hidden_any_colour, as a case input
SEEDED_SHAPE = (8, 6, 7)  # [z, y, x] of the seeded grids: 8 layers, so the last band has 2
SEEDED_COLOURS = (RED, BLUE, YELLOW, WHITE)
SEEDED_FILLED_PERCENT = 80
SEEDED_VISIBLE_PERCENT = 60
SEEDED_BASE_LAYERS = 2


class FixtureRecord(NamedTuple):
    """One case: the function, its inputs, the inputs it changed (after) and its output."""

    function: str
    inputs: dict[str, object]
    inputs_after: dict[str, object]
    output: object


class _FigureOutput(NamedTuple):
    """The pieces as rows, the counts (bricks, plates, bridged, stacked), the printed lines and the packing colours of
    the stand's layers (the figure packing never reads them; the stand of P6 does)."""

    pieces: NDArray[np.int32]
    counts: list[int]
    lines: list[str]
    base_colours: NDArray[np.uint8]


class FigureSetting(NamedTuple):
    """A case's settings: the packing settings and base.hidden_any_colour, and whether it packs from the stock."""

    packing: dict[str, bool]
    base_hidden_any_colour: bool
    uses_stock: bool


def figure_options(setting: FigureSetting) -> BuildOptions:
    """BuildOptions with the setting (the figure packing reads no other option)."""
    defaults = BuildOptions()
    return dataclasses.replace(
        defaults,
        packing=dataclasses.replace(defaults.packing, **setting.packing),
        base=dataclasses.replace(defaults.base, hidden_any_colour=setting.base_hidden_any_colour),
    )


def _piece_rows(bricks: list[PlacedBrick]) -> NDArray[np.int32]:
    """The placed pieces as rows (x, y, z, width, depth, height, colour)."""
    rows = [[b.x, b.y, b.z, b.w, b.d, b.h_plates, b.color] for b in bricks]
    return np.asarray(rows, np.int32).reshape(-1, 7)


def pack_figure(cells: PackingCells, options: BuildOptions, stock: Stock | None) -> tuple[placement._Packer, list[str]]:
    """The figure part of optimize_brick_placement, as it runs there; returns the packer and the printed lines."""
    printed = io.StringIO()
    with contextlib.redirect_stdout(printed):
        voxel_colours = (
            harmonize_bands(cells.grid, cells.colours) if options.packing.harmonize_bricks else cells.colours
        )
        colours = placement._packing_colours(cells, voxel_colours, options, stock)
        packer = placement._Packer(cells.grid, voxel_colours, colours, cells.base_layers, stock)
        if options.packing.prefer_bricks:
            packer.pack_bricks_all_phases_then_plates()
        else:
            packer.pack_figure_bands()
    return packer, printed.getvalue().splitlines()


def _figure_record(
    inputs: dict[str, object], cells: PackingCells, setting: FigureSetting, stock: Stock | None
) -> FixtureRecord:
    packer, lines = pack_figure(cells, figure_options(setting), stock)
    counts = [packer.brick_count, packer.plate_count, packer.bridged, packer.stacked]
    output = _FigureOutput(_piece_rows(packer.bricks), counts, lines, packer.colours[: cells.base_layers].copy())
    after: dict[str, object] = {} if stock is None else {"used": ledger_rows(stock.used)}
    return FixtureRecord(FIGURE_FUNCTION, inputs, after, output)


def golden_cells(golden_dir: Path, model: str) -> tuple[PackingCells, dict[str, Any]]:
    """The cells optimize_brick_placement got in a golden build, and the stage's inputs."""
    folder = golden_dir / model
    inputs: dict[str, Any] = read_stage_record(folder, PLACEMENT_STAGE)["inputs"]
    cells = inputs["cells"]
    packing_cells = PackingCells(
        read_fixture_array(folder, cells["grid"]).astype(np.bool_),
        read_fixture_array(folder, cells["colours"]).astype(np.uint8),
        read_fixture_array(folder, cells["visible"]).astype(np.bool_),
        read_fixture_array(folder, cells["fill"]).astype(np.bool_),
        int(cells["base_layers"]),
    )
    return packing_cells, inputs


def stage_setting(stage_inputs: dict[str, Any], public_stock: Stock) -> FigureSetting:
    """The golden build's own setting; its stock must be the public one, unused."""
    stock = stage_inputs.get("stock")
    if stock is not None and (stock["used"]["pairs"] or len(stock["have"]["pairs"]) != len(public_stock.have)):
        raise AssertionError("the golden stock is not the unused public stock")
    packing = stage_inputs["options"]["packing"]
    return FigureSetting(
        {name: bool(packing[name]) for name in PACKING_SETTINGS},
        bool(stage_inputs["options"]["base"]["hidden_any_colour"]),
        stock is not None,
    )


def _changed_inputs(setting: FigureSetting, stage: FigureSetting) -> dict[str, object]:
    """The settings of a case that differ from the stage's, and the stock file it packs from."""
    inputs: dict[str, object] = {name: value for name, value in setting.packing.items() if value != stage.packing[name]}
    if setting.base_hidden_any_colour != stage.base_hidden_any_colour:
        inputs[BASE_HIDDEN_SETTING] = setting.base_hidden_any_colour
    if setting.uses_stock:
        inputs["stock_file"] = PUBLIC_STOCK_NAME
    return inputs


def _variants(stage: FigureSetting) -> dict[str, FigureSetting]:
    """The stage's setting and one switch of each packing setting, the base setting and the stock."""
    variants = {"own": stage}
    for name in PACKING_SETTINGS:
        variants[name] = stage._replace(packing={**stage.packing, name: not stage.packing[name]})
    variants[BASE_HIDDEN_SETTING] = stage._replace(base_hidden_any_colour=not stage.base_hidden_any_colour)
    variants["stock" if not stage.uses_stock else "no_stock"] = stage._replace(uses_stock=not stage.uses_stock)
    return variants


def _golden_cases(golden_dir: Path, public_stock: Stock) -> dict[str, FixtureRecord]:
    cases: dict[str, FixtureRecord] = {}
    for model in GOLDEN_MODELS:
        cells, stage_inputs = golden_cells(golden_dir, model)
        stage = stage_setting(stage_inputs, public_stock)
        for variant, setting in _variants(stage).items():
            inputs = {"golden_case": model, "stage": PLACEMENT_STAGE, **_changed_inputs(setting, stage)}
            stock = public_stock.fork() if setting.uses_stock else None
            cases[f"{model}_{variant}"] = _figure_record(inputs, cells, setting, stock)
    return cases


def _seeded_cells(seed: int, base_layers: int, *, with_visible: bool) -> PackingCells:
    """Seeded filled cells and colours (integer draws); visible cells drawn too, or unknown."""
    random_state = np.random.RandomState(seed)
    grid = random_state.randint(0, 100, size=SEEDED_SHAPE) < SEEDED_FILLED_PERCENT
    colours = np.asarray(SEEDED_COLOURS, np.uint8)[random_state.randint(0, len(SEEDED_COLOURS), size=SEEDED_SHAPE)]
    visible = random_state.randint(0, 100, size=SEEDED_SHAPE) < SEEDED_VISIBLE_PERCENT
    return PackingCells(grid, colours, visible & grid if with_visible else None, None, base_layers)


def _default_setting() -> FigureSetting:
    """The setting of BuildOptions(), without stock."""
    defaults = BuildOptions()
    packing = {name: bool(getattr(defaults.packing, name)) for name in PACKING_SETTINGS}
    return FigureSetting(packing, defaults.base.hidden_any_colour, uses_stock=False)


def _seeded_cases(public_stock: Stock) -> dict[str, FixtureRecord]:
    """Small seeded grids: no base, no visibility, a base with stock, each band style. Their settings are written
    where they differ from BuildOptions()."""
    plain = _default_setting()
    scenes = {
        "seed_0_no_base": (_seeded_cells(0, 0, with_visible=True), plain),
        "seed_1_unknown_visible": (_seeded_cells(1, 0, with_visible=False), plain),
        "seed_2_base_prefer_bricks": (
            _seeded_cells(2, SEEDED_BASE_LAYERS, with_visible=True),
            plain._replace(packing={**plain.packing, "prefer_bricks": True}),
        ),
        "seed_3_base_stock": (_seeded_cells(3, SEEDED_BASE_LAYERS, with_visible=True), plain._replace(uses_stock=True)),
        "seed_4_harmonize_stock_strict_base": (
            _seeded_cells(4, SEEDED_BASE_LAYERS, with_visible=True),
            FigureSetting(
                {"prefer_bricks": False, "harmonize_bricks": True, "hidden_any_colour": False},
                base_hidden_any_colour=False,
                uses_stock=True,
            ),
        ),
    }
    cases: dict[str, FixtureRecord] = {}
    for name, (cells, setting) in scenes.items():
        inputs: dict[str, object] = {"cells": cells.grid, "colours": cells.colours, "base_layers": cells.base_layers}
        if cells.visible is not None:
            inputs["visible"] = cells.visible
        inputs |= _changed_inputs(setting, plain)
        stock = public_stock.fork() if setting.uses_stock else None
        cases[name] = _figure_record(inputs, cells, setting, stock)
    return cases


def cases(golden_dir: Path, public_stock: Stock) -> dict[str, FixtureRecord]:
    """Every case by name. golden_dir holds the golden packs (robot, frog, bear)."""
    return _golden_cases(golden_dir, public_stock) | _seeded_cases(public_stock)


def write_records(folder: Path, records: dict[str, FixtureRecord]) -> Path:
    """Write records as a fixture pack into folder (which must not exist yet); returns the folder."""
    folder.mkdir(parents=True)
    pack = FixturePackWriter(folder)
    encoder = FixtureEncoder(pack, {})
    for name, case in records.items():
        record = {
            "function": case.function,
            "inputs": {key: encoder.encode(value, f"{name}.in.{key}") for key, value in case.inputs.items()},
            "inputs_after": {
                key: encoder.encode(value, f"{name}.after.{key}") for key, value in case.inputs_after.items()
            },
            "output": encoder.encode(case.output, f"{name}.out"),
        }
        encoder.write_stage(name, record)
    pack.finish()
    return folder


def write_placement_fixtures(parity_data_dir: Path, golden_dir: Path, public_stock: Stock) -> Path:
    """Write parity_data_dir/placement/ (which must not exist yet) from the golden packs in golden_dir; returns that
    folder."""
    return write_records(parity_data_dir / PLACEMENT_FOLDER_NAME, cases(golden_dir, public_stock))
