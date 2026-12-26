"""Parity fixtures of the C++ build order and owned layers (`itb::analysis`, P6.5): image_to_bricks/analysis/
build_order.py `plan_build` (the sub-assemblies of the parts that hang in the air, with their nesting, join layers,
joining pieces, colour indexes, "blocked from above" and "compact" flags, step layers and the floating pieces) and
image_to_bricks/instructions/owned_layers.py (`allocate_owned_pieces`, `ownership_by_layer`,
`count_complete_layers_from_bottom`).

A case names its pieces instead of copying them: `golden` (the final model of a golden build, its model file) or
`chain` (the output of a case of the packing_chain pack, the option sets of the Gate P5 chain); a hand-built scene
(build_order_scenes.py) stores its pieces (rows x, y, z, width, depth, height, colour, notch) and its stock (`have`,
`l_have`). A case with `stock_file` is counted against that file of tests/fixtures/public.

The output is in columns, each a list of numbers or names on one line. Row 0 of the plan columns is the main model
(name "", join layer -1, the lists of its pieces empty), the others are its sub-assemblies and theirs, depth first in
page order: `names`, `heads` (join layer, colour index, blocked, compact per row) and the length-prefixed lists
`joining`, `pieces`, `steps` and `floating` (pairs: piece, clamping layer).

The owned layers are `owned` (a uint8 array, one per piece), `layers` (the layer of each record), `counts` (owned and to
buy per record), `kinds` (per record the number of numbers, then six per kind: 0, height, long side, short side, colour,
count for a rectangle, or 1, height, colour, 0, 0, count for an L piece) and `complete` (layers complete from the
bottom). `direct_*` are the same for the pieces placed directly in the main model. The kinds and `direct_*` are stored
for the golden builds and the scenes; the option sets keep the plan, `owned`, `layers`, `counts` and `complete`.

Every value is an integer or text, so the fixtures are the same on every platform. make_stage_fixtures.py writes them,
so `--check` finds stale ones."""

from collections.abc import Sequence
from pathlib import Path
from typing import Any, NamedTuple

import numpy as np
from parity.build_order_scenes import SCENES, Scene
from parity.fixture_pack import read_pack
from parity.l_accent_scenes import piece_rows_with_notch
from parity.layer_packer_fixtures import PUBLIC_STOCK_NAME
from parity.packing_chain_fixtures import PACKING_CHAIN_FOLDER_NAME
from parity.parallel_jobs import Job, run_jobs
from parity.placement_fixtures import FixtureRecord, write_records
from parity.stability_fixtures import JsonObject
from parity.stage_encoding import read_fixture_array, read_stage_record
from parity.stage_model import load_final_model

from image_to_bricks.analysis import build_order
from image_to_bricks.instructions import owned_layers
from image_to_bricks.model import PlacedBrick
from image_to_bricks.stock import Stock, make_key

BUILD_ORDER_FOLDER_NAME = "build_order"
BUILD_ORDER_FUNCTION = (
    "image_to_bricks.analysis.build_order.plan_build and instructions.owned_layers.ownership_by_layer"
)
GOLDEN_MODELS = ("robot", "frog", "bear")
MAIN_MODEL_NAME = ""
MAIN_MODEL_JOIN_LAYER = -1
L_PIECE_FOOTPRINT = (2, 2)
L_SHAPE_TEXT = "Corner, L, 3 studs"  # a shape that Stock reads as an L piece (stock._is_l_shape)
RECTANGLE_KIND, L_PIECE_KIND = 0, 1  # the first number of a kind in `kinds`


class _PlanRow(NamedTuple):
    """One row of the plan: the main model or a sub-assembly, its pieces by index."""

    name: str
    head: list[int]
    joining: list[int]
    pieces: list[int]
    steps: list[int]
    floating: list[int]


def _with_length(values: Sequence[int]) -> list[int]:
    """The values with their number in front, so that lists of different lengths share one flat list."""
    return [len(values), *values]


def _floating_pairs(floating: dict[int, int], index_of: dict[int, int]) -> list[int]:
    """The floating pieces as the pairs piece index, clamping layer, in Python's order."""
    return [number for piece_id, layer in floating.items() for number in (index_of[piece_id], layer)]


def _plan_rows(pieces: Sequence[PlacedBrick]) -> list[_PlanRow]:
    """The main model's row, then the row of every sub-assembly, depth first in page order."""
    index_of = {id(piece): index for index, piece in enumerate(pieces)}
    plan = build_order.plan_build(list(pieces))
    rows = [
        _PlanRow(
            MAIN_MODEL_NAME,
            [MAIN_MODEL_JOIN_LAYER, 0, 0, 0],
            [],
            [],
            plan.step_layers,
            _floating_pairs(plan.floating, index_of),
        )
    ]
    for subassembly in plan.all_subassemblies():
        head = [
            subassembly.join_layer,
            subassembly.colour_index,
            int(subassembly.is_blocked_from_above),
            int(subassembly.is_compact),
        ]
        rows.append(
            _PlanRow(
                subassembly.name,
                head,
                [index_of[id(piece)] for piece in subassembly.joining_pieces],
                [index_of[id(piece)] for piece in subassembly.pieces],
                subassembly.step_layers,
                _floating_pairs(subassembly.build.floating, index_of),
            )
        )
    return rows


def _plan_columns(pieces: Sequence[PlacedBrick]) -> dict[str, object]:
    """The plan of the pieces in columns (see the module's notes)."""
    rows = _plan_rows(pieces)
    return {
        "names": [row.name for row in rows],
        "heads": [number for row in rows for number in row.head],
        "joining": [number for row in rows for number in _with_length(row.joining)],
        "pieces": [number for row in rows for number in _with_length(row.pieces)],
        "steps": [number for row in rows for number in _with_length(row.steps)],
        "floating": [number for row in rows for number in _with_length(row.floating)],
    }


def _kind_numbers(key: tuple[Any, ...], count: int) -> list[int]:
    """Six numbers for a kind to buy: an L piece is ("L", height, colour), a rectangle (height, long, short, colour)."""
    if key[0] == "L":
        return [L_PIECE_KIND, key[1], key[2], 0, 0, count]
    return [RECTANGLE_KIND, *key, count]


def _kind_columns(records: Sequence[owned_layers.LayerOwnership]) -> list[int]:
    """Per record the numbers of its kinds to buy, length-prefixed, in the order Python's Counter lists them."""
    return [
        number
        for record in records
        for number in _with_length(
            [n for key, count in record.to_buy_by_piece.items() for n in _kind_numbers(key, count)]
        )
    ]


def _ownership_columns(
    records: Sequence[owned_layers.LayerOwnership], prefix: str, *, with_kinds: bool
) -> dict[str, object]:
    """The layers, their counts and the layers complete from the bottom in columns named prefix + the column, and the
    kinds to buy when with_kinds (they follow from the pieces and `owned`, and fill most of a pack)."""
    columns: dict[str, object] = {
        f"{prefix}layers": [record.layer for record in records],
        f"{prefix}counts": [number for record in records for number in (record.owned_pieces, record.pieces_to_buy)],
        f"{prefix}complete": owned_layers.count_complete_layers_from_bottom(list(records)),
    }
    if with_kinds:
        columns[f"{prefix}kinds"] = _kind_columns(records)
    return columns


def _owned_columns(pieces: Sequence[PlacedBrick], stock: Stock, *, in_detail: bool) -> dict[str, object]:
    """The owned layers of the pieces against the stock; in detail also their kinds to buy and the layers of the pieces
    placed directly in the main model."""
    is_owned = owned_layers.allocate_owned_pieces(pieces, stock)
    columns: dict[str, object] = {"owned": np.asarray([is_owned[id(piece)] for piece in pieces], np.uint8)}
    columns |= _ownership_columns(owned_layers.ownership_by_layer(pieces, is_owned), "", with_kinds=in_detail)
    if in_detail:
        direct = owned_layers.ownership_by_layer(
            build_order.plan_build(list(pieces)).pieces_placed_directly(), is_owned
        )
        columns |= _ownership_columns(direct, "direct_", with_kinds=True)
    return columns


def _output(pieces: Sequence[PlacedBrick], stock: Stock | None, *, in_detail: bool) -> JsonObject:
    """The plan, and the owned layers when there is a stock (in detail for the golden builds and the scenes)."""
    columns = _plan_columns(pieces)
    if stock is not None:
        columns |= _owned_columns(pieces, stock, in_detail=in_detail)
    return JsonObject(columns)


def _scene_stock(scene: Scene) -> Stock:
    """The stock of a scene."""
    have = {make_key(height, width, depth, colour): count for height, width, depth, colour, count in scene.stock.have}
    specials = {
        (height, *L_PIECE_FOOTPRINT, colour, L_SHAPE_TEXT): count for height, colour, count in scene.stock.l_have
    }
    return Stock(have=have, specials=specials)


def _golden_case(name: str, parity_data_dir: Path, public_stock: Stock) -> tuple[str, FixtureRecord]:
    """The case of a golden build's final model, counted against the public stock."""
    pieces = load_final_model(parity_data_dir / name).bricks
    inputs: dict[str, object] = {"golden": name, "stock_file": PUBLIC_STOCK_NAME}
    return name, FixtureRecord(BUILD_ORDER_FUNCTION, inputs, {}, _output(pieces, public_stock, in_detail=True))


def _chain_case(name: str, parity_data_dir: Path, public_stock: Stock) -> tuple[str, FixtureRecord]:
    """The case of the pieces that a case of the packing_chain pack outputs; its stock is the chain's."""
    folder = parity_data_dir / PACKING_CHAIN_FOLDER_NAME
    record = read_stage_record(folder, name)
    rows = read_fixture_array(folder, record["output"]).reshape(-1, 8).tolist()
    pieces = [PlacedBrick(*(int(value) for value in row)) for row in rows]
    inputs: dict[str, object] = {"chain": name}
    has_stock = "stock_file" in record["inputs"]
    if has_stock:
        inputs["stock_file"] = PUBLIC_STOCK_NAME
    return name, FixtureRecord(
        BUILD_ORDER_FUNCTION, inputs, {}, _output(pieces, public_stock if has_stock else None, in_detail=False)
    )


def _scene_case(name: str) -> tuple[str, FixtureRecord]:
    """The case of a hand-built scene."""
    scene = SCENES[name]()
    inputs: dict[str, object] = {"pieces": piece_rows_with_notch(scene.pieces), "have": scene.stock.have}
    if scene.stock.l_have:
        inputs["l_have"] = scene.stock.l_have
    return name, FixtureRecord(
        BUILD_ORDER_FUNCTION, inputs, {}, _output(scene.pieces, _scene_stock(scene), in_detail=True)
    )


def cases(parity_data_dir: Path, public_stock: Stock) -> dict[str, FixtureRecord]:
    """Every case by name, built in parallel (parallel_jobs.py); the golden and packing_chain packs must be in
    parity_data_dir."""
    chain_names = sorted(read_pack(parity_data_dir / PACKING_CHAIN_FOLDER_NAME).record_by_case)
    jobs: list[Job[tuple[str, FixtureRecord]]] = [
        (_golden_case, (name, parity_data_dir, public_stock)) for name in GOLDEN_MODELS
    ]
    jobs += [(_chain_case, (name, parity_data_dir, public_stock)) for name in chain_names]
    jobs += [(_scene_case, (name,)) for name in SCENES]
    return dict(run_jobs(jobs))


def write_build_order_fixtures(parity_data_dir: Path, golden_dir: Path, public_stock: Stock) -> Path:
    """Write parity_data_dir/build_order/ (which must not exist yet) from the golden and packing_chain packs in
    golden_dir; returns that folder."""
    return write_records(parity_data_dir / BUILD_ORDER_FOLDER_NAME, cases(golden_dir, public_stock))
