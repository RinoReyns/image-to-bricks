"""Parity fixtures of the C++ layer packer (`itb::packing`, P5.1): what image_to_bricks/packing/layer_packer.py
(`pack_layer_staggered`, `brick_band`, `harmonize_bands`) makes of synthetic layers and of the layers of the golden
models.

The synthetic cases (layer_packer_scenes.py) show every rule: hidden cells (WILD) that join any colour and are scanned
last, both scan directions, the thin-strip guard, brick bonds of several phases, pieces bridging the joints below and
pieces exactly on an equal piece, and with a stock: owned before bought, sizes outside the standard list, the tie of
`any_owned_colour`, the three buy rules, no / one / a grid of fallback colours, a stock that runs out, plates and
bricks. The golden cases pack every layer of robot, frog and bear (the cells and colours `optimize_brick_placement`
gets), each layer over the one packed below it, scan direction alternating: once without stock, and for robot also
with the public stock, its hidden cells as WILD and the colours as fallback, under each buy rule. One case holds all
layers of a model; it names the golden pack and stock.csv instead of copying them (the C++ test reads both), so only
the pieces are stored. A band case holds the bands of every layer of its grid.

Each case of `cpp/tests/parity_data/layer_packer/cases.json` is in the stage-file form of stage_encoding.py; "function"
names the Python function (CHAIN_FUNCTION: every layer). Inputs that are None, and style flags that are False, are
left out. A stock is written as two int64 arrays of rows (height, long side, short side, colour,
count) in key order: "have" and "used" (and "used" after the call in "inputs_after"), so equal ledgers are stored once.
The packed pieces are an int32 array of rows (x, y, width, depth, colour), colour -1 for none; a chain's rows start
with z. The layers below name
only the pieces under the layer (ids renumbered from 0). Everything is integer (the scores are multiples of 0.5), so
the fixtures are the same on every platform. make_stage_fixtures.py writes them, so `--check` finds stale ones."""

import contextlib
import io
from collections import Counter
from pathlib import Path
from typing import Any, Literal, NamedTuple

import numpy as np
from numpy.typing import NDArray
from parity.fixture_pack import FixturePackWriter
from parity.layer_packer_scenes import (
    BLUE,
    BRICK,
    LAYER_SHAPE,
    PLATE,
    RED,
    Layer,
    full_layer,
    layer_below,
    make_stock,
    packed_below,
    seeded_layer,
    small_stock,
    strip_layer,
    used_stock,
)
from parity.stage_encoding import FixtureEncoder, read_fixture_array, read_stage_record

from image_to_bricks.packing import layer_packer
from image_to_bricks.packing.layer_packer import WILD, LayerBelow, PackedRect, PackStyle, StockUse
from image_to_bricks.stock import PieceKey, Stock

LAYER_PACKER_FOLDER_NAME = "layer_packer"
PACK_FUNCTION = "image_to_bricks.packing.layer_packer.pack_layer_staggered"
CHAIN_FUNCTION = PACK_FUNCTION + ", every layer"  # every layer of a golden model packed over the one below it
BAND_FUNCTION = "image_to_bricks.packing.layer_packer.brick_band"
HARMONIZE_FUNCTION = "image_to_bricks.packing.layer_packer.harmonize_bands"
GOLDEN_MODELS = ("robot", "frog", "bear")
STOCK_MODEL = "robot"  # the golden model packed with the public stock
PUBLIC_STOCK_NAME = "stock.csv"  # the public stock in tests/fixtures/public, which the C++ test loads itself
PLACEMENT_STAGE = "optimize_brick_placement"
NO_COLOUR = -1  # colour of a packed piece over hidden cells only that has none
SEEDS = (0, 1, 2, 3)
HIDDEN_PERCENT = 30
BAND_SHAPE = (8, 5, 6)  # [z, y, x] of the seeded band grids: 8 layers, so the last two are no band
BAND_COLOURS = (RED, BLUE, WILD)
BAND_FILLED_PERCENT = 80
STYLES: dict[str, PackStyle] = {
    "plain": PackStyle(),
    "flipped": PackStyle(is_flipped=True),
    "thin": PackStyle(avoids_thin_strips=True),
    "thin_flipped": PackStyle(is_flipped=True, avoids_thin_strips=True),
    "phase_0_0": PackStyle(phase=(0, 0)),
    "phase_2_1": PackStyle(phase=(2, 1)),
    "phase_3_3_flipped": PackStyle(is_flipped=True, phase=(3, 3)),
    "thin_phase_1_2": PackStyle(avoids_thin_strips=True, phase=(1, 2)),
}
BUY_RULES: dict[str, bool | Literal["exhausted"]] = {"buy": True, "never": False, "exhausted": "exhausted"}

type Buy = bool | Literal["exhausted"]


class _Record(NamedTuple):
    function: str
    inputs: dict[str, object]
    inputs_after: dict[str, object]
    output: object


class _Call(NamedTuple):
    """One call of pack_layer_staggered."""

    layer: Layer
    below: LayerBelow | None = None
    style: PackStyle = PackStyle()
    stock_use: StockUse | None = None


def _ledger_rows(counter: Counter[PieceKey]) -> NDArray[np.int64]:
    """A ledger as rows (height, long side, short side, colour, count) in key order."""
    return np.asarray([[*key, count] for key, count in counter.items()], np.int64).reshape(-1, 5)


def _packed_rows(packed: list[PackedRect]) -> NDArray[np.int32]:
    """Packed pieces as rows (x, y, width, depth, colour), colour NO_COLOUR for none."""
    rows = [[x, y, width, depth, NO_COLOUR if colour is None else colour] for x, y, width, depth, colour in packed]
    return np.asarray(rows, np.int32).reshape(-1, 5)


def _below_inputs(below: LayerBelow | None) -> dict[str, object]:
    """The layer below with only the pieces under the layer, renumbered in id order (nothing without one)."""
    if below is None:
        return {}
    ids = np.unique(below.piece_ids)
    ids = ids[ids >= 0]
    local_ids = np.full(below.piece_ids.shape, -1, np.int32)
    for local_id, piece_id in enumerate(ids):
        local_ids[below.piece_ids == piece_id] = local_id
    rects = np.asarray([below.rects[piece_id] for piece_id in ids], np.int32).reshape(-1, 4)
    return {"below_piece_ids": local_ids, "below_rects": rects}


def _stock_inputs(stock_use: StockUse | None) -> dict[str, object]:
    """The stock and its rules (nothing without stock; no fallback key without one)."""
    if stock_use is None:
        return {}
    inputs: dict[str, object] = {
        "have": _ledger_rows(stock_use.stock.have),
        "used": _ledger_rows(stock_use.stock.used),
        "height_plates": stock_use.height_plates,
        "buy": stock_use.buy,
    }
    if stock_use.fallback is not None:
        inputs["fallback"] = stock_use.fallback
    return inputs


def _style_inputs(style: PackStyle) -> dict[str, object]:
    """The style's flags that are set (a missing flag is False, a missing phase None)."""
    inputs: dict[str, object] = {}
    if style.is_flipped:
        inputs["is_flipped"] = True
    if style.avoids_thin_strips:
        inputs["avoids_thin_strips"] = True
    if style.phase is not None:
        inputs["phase"] = style.phase
    return inputs


def _pack_record(call: _Call) -> _Record:
    inputs: dict[str, object] = {
        "layer": call.layer.cells,
        "colours": call.layer.colours,
        **_below_inputs(call.below),
        **_style_inputs(call.style),
        **_stock_inputs(call.stock_use),
    }
    packed = layer_packer.pack_layer_staggered(
        call.layer.cells, call.layer.colours, call.below, call.style, call.stock_use
    )
    after: dict[str, object] = {} if call.stock_use is None else {"used": _ledger_rows(call.stock_use.stock.used)}
    return _Record(PACK_FUNCTION, inputs, after, _packed_rows(packed))


def _stock_use(stock: Stock, buy: Buy, fallback: int | NDArray[Any] | None = None, height: int = PLATE) -> StockUse:
    return StockUse(stock, height, fallback, buy)


def _style_cases() -> dict[str, _Record]:
    """Every style on seeded layers, on the strip layer, with and without a layer below."""
    cases: dict[str, _Record] = {}
    below = packed_below(seeded_layer(9, 0), PackStyle())
    for style_name, style in STYLES.items():
        cases[f"strips_{style_name}"] = _pack_record(_Call(strip_layer(), style=style))
        for seed in SEEDS:
            layer = seeded_layer(seed, HIDDEN_PERCENT)
            cases[f"seed_{seed}_{style_name}"] = _pack_record(_Call(layer, style=style))
            cases[f"seed_{seed}_{style_name}_over_seed_9"] = _pack_record(_Call(layer, below, style))
    return cases


def _stagger_cases() -> dict[str, _Record]:
    """Layers over themselves (equal pieces stacked: the penalty) and over their own flipped packing."""
    cases: dict[str, _Record] = {}
    for seed in SEEDS:
        layer = seeded_layer(seed, 0)
        for below_name, below_style in (("same", PackStyle()), ("flipped", PackStyle(is_flipped=True))):
            below = packed_below(layer, below_style)
            cases[f"seed_{seed}_over_itself_{below_name}"] = _pack_record(_Call(layer, below))
    full = full_layer((4, 8), RED)
    cases["full_over_itself"] = _pack_record(_Call(full, packed_below(full, PackStyle())))
    return cases


def _edge_cases() -> dict[str, _Record]:
    return {
        "empty_layer": _pack_record(_Call(Layer(np.zeros((3, 4), np.bool_), np.zeros((3, 4), np.uint8)))),
        "all_hidden": _pack_record(_Call(full_layer((5, 7), WILD))),
        "all_hidden_flipped": _pack_record(_Call(full_layer((5, 7), WILD), style=PackStyle(is_flipped=True))),
        "one_row": _pack_record(_Call(seeded_layer(4, HIDDEN_PERCENT, (1, 11)))),
        "one_column": _pack_record(_Call(seeded_layer(5, HIDDEN_PERCENT, (9, 1)), style=PackStyle(is_flipped=True))),
        "checkerboard": _pack_record(_Call(_checkerboard())),
    }


def _checkerboard() -> Layer:
    """Two colours in a checkerboard, every other cell hidden: hidden cells join either neighbour."""
    rows, columns = np.indices(LAYER_SHAPE)
    colours = np.where((rows + columns) % 2 == 0, RED, BLUE).astype(np.uint8)
    colours[(rows % 2 == 1) & (columns % 3 == 0)] = WILD
    return Layer(np.ones(LAYER_SHAPE, np.bool_), colours)


def _stock_cases() -> dict[str, _Record]:
    """Every buy rule and fallback with a fresh and a used stock, plates and bricks."""
    cases: dict[str, _Record] = {}
    fallback_grid = seeded_layer(7, 20).colours
    fallbacks: dict[str, int | NDArray[Any] | None] = {"none": None, "int": BLUE, "grid": fallback_grid}
    stocks = {"fresh": small_stock, "used": used_stock}
    for seed in SEEDS[:2]:
        layer = seeded_layer(seed, HIDDEN_PERCENT)
        below = packed_below(seeded_layer(seed + 5, 0), PackStyle(is_flipped=True))
        for stock_name, stock in stocks.items():
            for buy_name, buy in BUY_RULES.items():
                for fallback_name, fallback in fallbacks.items():
                    name = f"stock_{stock_name}_{buy_name}_fallback_{fallback_name}_seed_{seed}"
                    cases[name] = _pack_record(_Call(layer, below, stock_use=_stock_use(stock(), buy, fallback)))
            cases[f"stock_{stock_name}_bricks_seed_{seed}"] = _pack_record(
                _Call(layer, stock_use=_stock_use(stock(), "exhausted", RED, BRICK))
            )
    cases |= _hidden_stock_cases()
    return cases | _stock_order_cases()


def _stock_order_cases() -> dict[str, _Record]:
    """Footprints of equal area from the stock (8 x 2 and 2 x 8 next to the standard 4 x 4, 6 x 2 and 2 x 6): the
    order of sizes_with decides; and a stack of equal pieces against single studs when only those are owned, where
    the size of the stack penalty decides."""
    red = full_layer(LAYER_SHAPE, RED)
    equal_areas = make_stock([(PLATE, 6, 2, RED, 2), (PLATE, 8, 2, RED, 2), (PLATE, 4, 4, RED, 2)], [])
    cases = {
        f"stock_equal_areas_{style_name}": _pack_record(
            _Call(red, style=STYLES[style_name], stock_use=_stock_use(equal_areas.fork(), BUY_RULES["buy"]))
        )
        for style_name in ("plain", "flipped")
    }
    cases["stock_equal_areas_blue"] = _pack_record(
        _Call(full_layer(LAYER_SHAPE, BLUE), stock_use=_stock_use(small_stock(), BUY_RULES["buy"]))
    )
    block = full_layer((2, 4), RED)
    below = layer_below([(0, 0, 2, 2, RED), (2, 0, 2, 2, RED)], (2, 4))
    squares_and_studs = make_stock([(PLATE, 2, 2, RED, 2), (PLATE, 1, 1, RED, 8)], [])
    cases["stock_stacked_square_or_studs"] = _pack_record(
        _Call(block, below, stock_use=_stock_use(squares_and_studs, BUY_RULES["never"]))
    )
    return cases


def _hidden_stock_cases() -> dict[str, _Record]:
    """Hidden cells only, so the colour comes from any_owned_colour or the fallback; and a stock that runs out."""
    hidden = full_layer((6, 9), WILD)
    tie = make_stock([(PLATE, 2, 2, BLUE, 3), (PLATE, 2, 2, RED, 3)], [])
    scarce = make_stock([(PLATE, 4, 2, RED, 2), (PLATE, 2, 2, RED, 1), (PLATE, 1, 1, RED, 3)], [])
    cases: dict[str, _Record] = {}
    for buy_name, buy in BUY_RULES.items():
        for fallback_name, fallback in {"none": None, "int": RED, "grid": seeded_layer(8, 40, (6, 9)).colours}.items():
            stock_use = _stock_use(small_stock(), buy, fallback)
            cases[f"hidden_{buy_name}_fallback_{fallback_name}"] = _pack_record(_Call(hidden, stock_use=stock_use))
        cases[f"hidden_tie_{buy_name}"] = _pack_record(_Call(hidden, stock_use=_stock_use(tie, buy)))
        red = full_layer((5, 9), RED)
        cases[f"runs_out_{buy_name}"] = _pack_record(_Call(red, stock_use=_stock_use(scarce.fork(), buy)))
        cases[f"runs_out_{buy_name}_thin_flipped"] = _pack_record(
            _Call(red, style=STYLES["thin_flipped"], stock_use=_stock_use(scarce.fork(), buy))
        )
    return cases


def _placement_cells(golden_dir: Path, model: str) -> tuple[NDArray[np.bool_], NDArray[np.uint8], NDArray[np.bool_]]:
    """The cells, colours and visible cells that optimize_brick_placement got in a golden build."""
    folder = golden_dir / model
    cells = read_stage_record(folder, PLACEMENT_STAGE)["inputs"]["cells"]
    return (
        read_fixture_array(folder, cells["grid"]).astype(np.bool_),
        read_fixture_array(folder, cells["colours"]).astype(np.uint8),
        read_fixture_array(folder, cells["visible"]).astype(np.bool_),
    )


def _golden_input(model: str) -> dict[str, object]:
    """Where a case's cells are: the inputs of optimize_brick_placement in the golden pack of the model."""
    return {"golden_case": model, "stage": PLACEMENT_STAGE}


class _StockRules(NamedTuple):
    """The stock of a golden chain: one stock for all layers, the fallback colours [z, y, x] and the buy rule."""

    stock: Stock
    fallback: NDArray[np.uint8]
    buy: Buy


def _chain(grid: NDArray[np.bool_], colours: NDArray[np.uint8], rules: _StockRules | None) -> NDArray[np.int32]:
    """Pack every layer over the pieces packed below it, scan direction alternating (as placement.py does).
    Returns rows (z, x, y, width, depth, colour)."""
    owner = np.full(grid.shape, -1, np.int32)
    rects: list[tuple[int, int, int, int]] = []
    rows: list[list[int]] = []
    for z in range(grid.shape[0]):
        below = LayerBelow(owner[z - 1].copy(), list(rects)) if z > 0 else None
        stock_use = None if rules is None else StockUse(rules.stock, PLATE, rules.fallback[z], rules.buy)
        packed = layer_packer.pack_layer_staggered(
            grid[z], colours[z], below, PackStyle(is_flipped=bool(z % 2)), stock_use
        )
        for x, y, width, depth, colour in _packed_rows(packed).tolist():
            owner[z, y : y + depth, x : x + width] = len(rects)
            rects.append((x, y, width, depth))
            rows.append([z, x, y, width, depth, colour])
    return np.asarray(rows, np.int32).reshape(-1, 6)


def _golden_cases(golden_dir: Path, public_stock: Stock) -> dict[str, _Record]:
    """Every layer of each golden model in one case; robot also with the public stock (stock.csv) under each buy
    rule, its hidden cells as WILD."""
    cases: dict[str, _Record] = {}
    for model in GOLDEN_MODELS:
        grid, colours, visible = _placement_cells(golden_dir, model)
        cases[f"{model}_layers"] = _Record(CHAIN_FUNCTION, _golden_input(model), {}, _chain(grid, colours, None))
        if model != STOCK_MODEL:
            continue
        hidden_wild = np.where(visible, colours, WILD).astype(np.uint8)
        for buy_name, buy in BUY_RULES.items():
            rules = _StockRules(public_stock.fork(), colours, buy)
            output = _chain(grid, hidden_wild, rules)
            inputs = {**_golden_input(model), "stock_file": PUBLIC_STOCK_NAME, "buy": buy}
            after: dict[str, object] = {"used": _ledger_rows(rules.stock.used)}
            cases[f"{model}_stock_{buy_name}_layers"] = _Record(CHAIN_FUNCTION, inputs, after, output)
    return cases


def _band_record(inputs: dict[str, object], grid: NDArray[np.bool_], colours: NDArray[np.uint8]) -> _Record:
    """brick_band of every layer that has two above it: the cells and colours stacked [z, y, x]."""
    bands = [layer_packer.brick_band(grid, colours, z) for z in range(grid.shape[0] - 2)]
    output = [np.stack([band[0] for band in bands]), np.stack([band[1] for band in bands])]
    return _Record(BAND_FUNCTION, inputs, {}, output)


def _band_cases(golden_dir: Path) -> dict[str, _Record]:
    """brick_band and harmonize_bands of seeded grids (3 colours with WILD, 8 layers) and of the golden robot."""
    cases: dict[str, _Record] = {}
    grids: dict[str, tuple[dict[str, object], NDArray[np.bool_], NDArray[np.uint8]]] = {}
    for seed in SEEDS[:3]:
        grid, colours = _seeded_band_grid(seed)
        grids[f"seed_{seed}"] = ({"cells": grid, "colours": colours}, grid, colours)
    robot_grid, robot_colours, _ = _placement_cells(golden_dir, STOCK_MODEL)
    grids[STOCK_MODEL] = (_golden_input(STOCK_MODEL), robot_grid, robot_colours)
    for name, (inputs, grid, colours) in grids.items():
        cases[f"band_{name}"] = _band_record(inputs, grid, colours)
        with contextlib.redirect_stdout(io.StringIO()):
            harmonized = layer_packer.harmonize_bands(grid, colours)
        cases[f"harmonize_{name}"] = _Record(HARMONIZE_FUNCTION, inputs, {}, harmonized)
    return cases


def _seeded_band_grid(seed: int) -> tuple[NDArray[np.bool_], NDArray[np.uint8]]:
    random_state = np.random.RandomState(seed)
    grid = random_state.randint(0, 100, size=BAND_SHAPE) < BAND_FILLED_PERCENT
    colours = np.asarray(BAND_COLOURS, np.uint8)[random_state.randint(0, len(BAND_COLOURS), size=BAND_SHAPE)]
    return grid, colours


def cases(golden_dir: Path, public_stock: Stock) -> dict[str, _Record]:
    """Every case by name. golden_dir holds the golden packs (robot, frog, bear)."""
    return (
        _style_cases()
        | _stagger_cases()
        | _edge_cases()
        | _stock_cases()
        | _golden_cases(golden_dir, public_stock)
        | _band_cases(golden_dir)
    )


def write_layer_packer_fixtures(parity_data_dir: Path, golden_dir: Path, public_stock: Stock) -> Path:
    """Write parity_data_dir/layer_packer/ (which must not exist yet) from the golden packs in golden_dir; returns
    that folder."""
    folder = parity_data_dir / LAYER_PACKER_FOLDER_NAME
    folder.mkdir(parents=True)
    pack = FixturePackWriter(folder)
    encoder = FixtureEncoder(pack, {})
    for name, case in cases(golden_dir, public_stock).items():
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
