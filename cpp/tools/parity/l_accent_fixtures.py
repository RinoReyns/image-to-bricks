"""Parity fixtures of the C++ L-piece pass and the accents (`itb::packing::swap_in_l_pieces`, `find_l_candidates`,
`l_demand`, `apply_accents`, `find_mergeable_footprint`, P5.5): what image_to_bricks/packing/placement.py
`_swap_in_l_pieces` (l_pieces.py) makes of the pieces after the anchoring and merging, and what accents.py
`apply_accents` (with accent_merge.py) makes of the finished pieces.

An L case names a passes case of the anchor_merge pack (`anchor_merge_case`): the C++ test takes Python's pieces after
those passes, the context of that case's repair case (grid, visible cells, stand layers, hang_min) and its stock ledger
after the passes. Where that case has no stock, `stock_file` names the public stock, which counts the pieces (a fresh
ledger). `l_extra` adds owned L pieces (rows height, colour, count) to the stock: the public stock owns corner plates of
two colours only, so the `l_rich` variant owns plates and bricks of every colour the model's places want, and two
hidden-only colours. `l_skip_boxes` are --l-skip-box boxes in the figure grid (rows z0, z1, y0, y1, x0, x1). The
output holds the pieces after the pass (rows x, y, z, width, depth, height, colour, notch), the L pieces placed, the
candidates (rows gain, z, height, x, y, notch, colour, visible colour; -1 for none) and the demand (rows height,
colour, places; -1 for hidden places) with the pieces it would save.

An accent case names an L case (`l_case`): the model is that case's grid with Python's pieces after the L pass, the
golden build's stand layers, base margin and front (`front` replaces it; "" = none), and the stock ledger after that
pass (`without_stock` drops it). The accents are rows (z0, z1, y0, y1, x0, x1 of the figure-grid box, colour, width,
depth, only colour or -1) and their notes; the writer picks them from the model, so each takes a known path: the
highest plate of a size, a plate of one colour only, plates merged into one, an owned special piece, none found. The
output holds the pieces, the accents (rows z, y, x) and their texts; after: the ledger and the owned rectangular
pieces that differ from the stock file's. The merge scenes and the L block scenes are in l_accent_scenes.py.

Each case of `cpp/tests/parity_data/l_accents/cases.json` is in the stage-file form of stage_encoding.py.
make_stage_fixtures.py writes them after the anchor_merge pack, so `--check` finds stale ones."""

import contextlib
import io
from collections import Counter
from collections.abc import Sequence
from pathlib import Path
from typing import Any, NamedTuple
from unittest import mock

import numpy as np
from numpy.typing import NDArray
from parity.anchor_merge_fixtures import (
    ANCHOR_MERGE_FOLDER_NAME,
    PASSES_FUNCTION,
    REPAIR_VARIANTS,
    STOCK_VARIANTS,
    _golden_input,
    _ledger,
    _pieces_of,
)
from parity.l_accent_scenes import (
    _candidate_rows,
    _l_ledger_rows,
    _none_as,
    _with_extra_l,
    piece_rows_with_notch,
    scene_cases,
)
from parity.layer_packer_fixtures import GOLDEN_MODELS, PUBLIC_STOCK_NAME, ledger_rows
from parity.parallel_jobs import Job, run_jobs
from parity.placement_fixtures import FixtureRecord, golden_cells, write_records
from parity.stage_encoding import read_fixture_array, read_stage_record
from parity.tie_repair_fixtures import _golden_build

from image_to_bricks.model import LegoModel, PlacedBrick
from image_to_bricks.options import Accent
from image_to_bricks.packing import accent_merge, accents, l_pieces, placement
from image_to_bricks.packing.placement import PassContext
from image_to_bricks.stock import Stock

L_ACCENTS_FOLDER_NAME = "l_accents"
L_FUNCTION = "image_to_bricks.packing.placement._swap_in_l_pieces"
ACCENTS_FUNCTION = "image_to_bricks.packing.accents.apply_accents"
OWN_VARIANT = "own"
L_RICH_VARIANT = "l_rich"
SKIP_VARIANT = "skip"
SKIP_MODEL = "robot"  # the golden model with an --l-skip-box case
L_RICH_COUNTS = {l_pieces.PLATE_HEIGHT: 3, l_pieces.BRICK_HEIGHT: 2}  # owned per colour in the l_rich variant
WHITE = 1
BLACK = 6
HIDDEN_ONLY_COLOURS = (BLACK, WHITE)  # owned in the l_rich variant for the hidden-only places
CHROME_SILVER = 25
PEARL_GOLD = 18
NOUGAT = 15  # the public stock owns 2x2 corner plates in Nougat, and more 2x2 plates: the count stays
# special pieces added to the stock of an accent case (rows height, width, depth, colour, count): the 1x1 and 2x1
# Pearl Gold accents count them as owned (the stock file has no Pearl Gold); the 1x2 Chrome Silver accent finds fewer
# owned than the specials list, so `have` grows to the specials' count
SPECIALS_EXTRA = np.asarray(
    [[1, 1, 1, PEARL_GOLD, 3], [1, 2, 1, PEARL_GOLD, 2], [1, 1, 2, CHROME_SILVER, 25]], np.int64
)
MERGE_SIZES = ((2, 2), (1, 2), (2, 1), (1, 3), (3, 1), (2, 3), (3, 2), (2, 4))  # tried for the merged-plate accent
MISSING_SIZE = (8, 8)  # no plate of this size exists: the accent finds nothing
FRONT_VARIANTS = {"no_front": "", "plus_x": "+x", "minus_x": "-x", "plus_y": "+y"}  # robot accents with another front
NO_STOCK_VARIANT = "no_stock"


class _LOutput(NamedTuple):
    """The pieces after the L pass, the L pieces placed, the candidates and the demand."""

    pieces: NDArray[np.int32]
    placed: int
    candidates: NDArray[np.int32]
    demand: NDArray[np.int32]
    saved: int


class _AccentOutput(NamedTuple):
    """The pieces after the accents, where the accents sit and their texts."""

    pieces: NDArray[np.int32]
    accents: NDArray[np.int32]
    texts: list[str]


def _demand_rows(places: Counter[l_pieces.DemandKey]) -> NDArray[np.int32]:
    rows = [[height, _none_as(colour), count] for (height, colour), count in places.items()]
    return np.asarray(rows, np.int32).reshape(-1, 3)


def _passes_input(golden_dir: Path, name: str, public_stock: Stock) -> tuple[PassContext, list[PlacedBrick], bool]:
    """The context, Python's pieces after the anchor_merge case `name` and whether the stock was recounted (the case
    has none)."""
    folder = golden_dir / ANCHOR_MERGE_FOLDER_NAME
    record: dict[str, Any] = read_stage_record(folder, name)
    if record["function"] != PASSES_FUNCTION:
        raise AssertionError(f"{name} is not a passes case")
    model, variant = record["inputs"]["repair_case"].split("_", 1)
    context = _golden_input(golden_dir, model, variant, public_stock).context
    bricks = _pieces_of(read_fixture_array(folder, record["output"]["merged"]))
    if context.stock is None:
        return (
            PassContext(
                context.grid, context.visible, context.base_layers, context.hang_min, public_stock.recount(bricks)
            ),
            bricks,
            True,
        )
    context.stock.used = _ledger(read_fixture_array(folder, record["inputs_after"]["used"]))
    return context, bricks, False


def _margin(golden_dir: Path, model: str) -> int:
    """The base margin optimize_brick_placement got in the golden build (0 without a base)."""
    _, stage_inputs = golden_cells(golden_dir, model)
    base = stage_inputs["options"]["base"]
    return int(base["margin_studs"]) if int(base["plates"]) > 0 else 0


def _l_record(
    inputs: dict[str, object],
    context: PassContext,
    bricks: list[PlacedBrick],
    margin: int,
    skip_boxes: Sequence[tuple[slice, slice, slice]],
) -> FixtureRecord:
    """Run the L pass as the build runs it and record its result, its candidates and the demand."""
    stock = context.stock
    if stock is None:
        raise AssertionError("an L case needs a stock")
    skip = tuple(placement._figure_box_to_grid(box, context.base_layers, margin) for box in skip_boxes)
    candidates = l_pieces.find_candidates(bricks, context.grid, context.visible, stock.fork(), skip)
    places, saved = l_pieces.demand(bricks, context.grid, context.visible, skip)
    placed: list[int] = []
    run_pass = l_pieces.use_l_pieces

    def counting(
        pieces: Sequence[PlacedBrick],
        grid: NDArray[np.bool_],
        visible: NDArray[np.bool_] | None,
        ledger: Stock | None,
        options: l_pieces.LOptions | None = None,
    ) -> tuple[list[PlacedBrick], int]:
        result, count = run_pass(pieces, grid, visible, ledger, options)
        placed.append(count)
        return result, count

    with mock.patch.object(l_pieces, "use_l_pieces", counting), contextlib.redirect_stdout(io.StringIO()):
        result = placement._swap_in_l_pieces(bricks, context, margin, list(skip_boxes))
    output = _LOutput(
        piece_rows_with_notch(result), placed[0], _candidate_rows(candidates), _demand_rows(places), saved
    )
    after: dict[str, object] = {"used": ledger_rows(stock.used), "l_used": _l_ledger_rows(stock.l_used)}
    return FixtureRecord(L_FUNCTION, inputs, after, output)


def _l_rich_rows(bricks: list[PlacedBrick], context: PassContext) -> NDArray[np.int64]:
    """Owned L pieces for every colour the model's places want, plus two hidden-only colours (rows height, colour,
    count)."""
    places, _ = l_pieces.demand(bricks, context.grid, context.visible)
    colours = sorted({colour for _, colour in places if colour is not None}) + list(HIDDEN_ONLY_COLOURS)
    rows = [[height, colour, count] for colour in colours for height, count in L_RICH_COUNTS.items()]
    return np.asarray(rows, np.int64).reshape(-1, 3)


def _skip_box_rows(golden_dir: Path, public_stock: Stock, margin: int) -> NDArray[np.int32]:
    """A figure box over the first L piece the own case places: that place is skipped."""
    context, bricks, _ = _passes_input(golden_dir, f"{SKIP_MODEL}_{OWN_VARIANT}", public_stock)
    stock = context.stock
    if stock is None:
        raise AssertionError("the skip model has a stock")
    with contextlib.redirect_stdout(io.StringIO()):
        result, _ = l_pieces.use_l_pieces(
            bricks,
            context.grid,
            context.visible,
            stock.fork(),
            l_pieces.LOptions(context.base_layers, context.hang_min),
        )
    first = next(b for b in result if b.notch >= 0)
    z0, y0, x0 = first.z - context.base_layers, first.y - margin, first.x - margin
    return np.asarray([[z0, z0 + first.h_plates, y0, y0 + l_pieces.L_BOX, x0, x0 + l_pieces.L_BOX]], np.int32)


def _boxes(rows: NDArray[Any]) -> list[tuple[slice, slice, slice]]:
    return [(slice(z0, z1), slice(y0, y1), slice(x0, x1)) for z0, z1, y0, y1, x0, x1 in np.asarray(rows).tolist()]


def _l_case(golden_dir: Path, public_stock: Stock, model: str, variant: str) -> tuple[str, FixtureRecord]:
    """The L pass after the anchor_merge case of a variant (`l_rich` and `skip` run on the own case)."""
    source = f"{model}_{OWN_VARIANT}" if variant in (L_RICH_VARIANT, SKIP_VARIANT) else f"{model}_{variant}"
    context, bricks, is_recounted = _passes_input(golden_dir, source, public_stock)
    margin = _margin(golden_dir, model)
    inputs: dict[str, object] = {"anchor_merge_case": source}
    if is_recounted:
        inputs["stock_file"] = PUBLIC_STOCK_NAME
    skip_rows: NDArray[np.int32] = np.zeros((0, 6), np.int32)
    if variant == L_RICH_VARIANT:
        rows = _l_rich_rows(bricks, context)
        inputs["l_extra"] = rows
        context = PassContext(
            context.grid,
            context.visible,
            context.base_layers,
            context.hang_min,
            _with_extra_l(context.stock or public_stock, rows),
        )
    if variant == SKIP_VARIANT:
        skip_rows = _skip_box_rows(golden_dir, public_stock, margin)
        inputs["l_skip_boxes"] = skip_rows
    if variant == OWN_VARIANT and model == SKIP_MODEL:
        _check_build_chain(golden_dir, model, context, bricks)
    return f"{model}_{variant}", _l_record(inputs, context, bricks, margin, _boxes(skip_rows))


def _check_build_chain(golden_dir: Path, model: str, context: PassContext, bricks: list[PlacedBrick]) -> None:
    """Fail unless the build hands the L pass the pieces and ledger of the own anchor_merge case and its L pass gives
    the build's final pieces (the robot build runs it last)."""
    cells, _ = golden_cells(golden_dir, model)
    options, stock = _golden_build(model)
    captured: list[tuple[list[PlacedBrick], Counter[Any]]] = []
    run_pass = l_pieces.use_l_pieces

    def capturing(
        pieces: Sequence[PlacedBrick],
        grid: NDArray[np.bool_],
        visible: NDArray[np.bool_] | None,
        ledger: Stock | None,
        options: l_pieces.LOptions | None = None,
    ) -> tuple[list[PlacedBrick], int]:
        captured.append((list(pieces), Counter(ledger.used if ledger is not None else {})))
        return run_pass(pieces, grid, visible, ledger, options)

    with mock.patch.object(l_pieces, "use_l_pieces", capturing), contextlib.redirect_stdout(io.StringIO()):
        final = placement.optimize_brick_placement(cells, options, stock)
    ((l_input, ledger),) = captured
    stored = context.stock.used if context.stock is not None else Counter()
    if l_input != bricks or list(ledger.items()) != list(stored.items()):
        raise AssertionError(f"{model}: the build's L pass input is not the own anchor_merge case's output")
    copy = PassContext(
        context.grid,
        context.visible,
        context.base_layers,
        context.hang_min,
        context.stock.fork() if context.stock is not None else None,
    )
    with contextlib.redirect_stdout(io.StringIO()):
        result = placement._swap_in_l_pieces(bricks, copy, _margin(golden_dir, model), [])
    if result != final.bricks:
        raise AssertionError(f"{model}: the L pass does not give the build's final pieces")


def _l_jobs(golden_dir: Path, public_stock: Stock) -> list[Job[tuple[str, FixtureRecord]]]:
    variants_by_model = {
        model: (*REPAIR_VARIANTS, STOCK_VARIANTS[model], L_RICH_VARIANT)
        + ((SKIP_VARIANT,) if model == SKIP_MODEL else ())
        for model in GOLDEN_MODELS
    }
    return [
        (_l_case, (golden_dir, public_stock, model, variant))
        for model, variants in variants_by_model.items()
        for variant in variants
    ]


# --- accents ------------------------------------------------------------------------------------------------------


def _figure_box(model: LegoModel) -> tuple[slice, slice, slice]:
    """The whole figure grid (the model grid without the stand's layers and the base margin)."""
    depth_z, depth_y, depth_x = model.grid.shape
    margin = model.base_margin
    return slice(0, depth_z - model.base_layers), slice(0, depth_y - 2 * margin), slice(0, depth_x - 2 * margin)


def _lower_half(box: tuple[slice, slice, slice]) -> tuple[slice, slice, slice]:
    z, y, x = box
    return slice(z.start, (z.start + z.stop) // 2), y, x


def _left_half(box: tuple[slice, slice, slice]) -> tuple[slice, slice, slice]:
    z, y, x = box
    return z, y, slice(x.start, (x.start + x.stop) // 2)


def _has_plate(model: LegoModel, size: tuple[int, int], colour: int) -> bool:
    wanted = sorted(size)
    return any(b.h_plates == 1 and sorted((b.w, b.d)) == wanted and b.color == colour for b in model.bricks)


def _merge_accent(model: LegoModel, box: tuple[slice, slice, slice]) -> Accent | None:
    """An accent that only a merge of smaller plates can serve: the first size and colour with no such plate and a
    mergeable footprint in the box."""
    is_in_box = accents._box_test(model, box)
    colours = sorted({b.color for b in model.bricks if b.z >= model.base_layers})
    for width, depth in MERGE_SIZES:
        for colour in colours:
            if _has_plate(model, (width, depth), colour):
                continue
            if accent_merge.find_mergeable_footprint(model.bricks, width, depth, colour, is_in_box) is not None:
                return Accent(box, CHROME_SILVER, width, depth, "merged, {front_stud}", colour)
    return None


def _accent_list(model: LegoModel) -> list[Accent]:
    """The accents of a model: each takes a known path of apply_accents."""
    box = _figure_box(model)
    top_colour = max(model.bricks, key=lambda b: (b.z, -b.y, -b.x)).color
    chosen = [
        Accent(box, PEARL_GOLD, 1, 1, "buckle at the {front_stud}", None),
        Accent(box, PEARL_GOLD, 2, 1, "", None),
        Accent(_left_half(_lower_half(box)), CHROME_SILVER, 1, 2, "eye {front_stud} and {front_stud}", top_colour),
        Accent(box, NOUGAT, 2, 2, "owned", None),
        Accent(box, CHROME_SILVER, *MISSING_SIZE, "never placed", top_colour),
    ]
    merge = _merge_accent(model, box)
    if merge is not None:
        chosen.insert(2, merge)
    return chosen


def _accent_rows(chosen: Sequence[Accent]) -> NDArray[np.int32]:
    rows = [
        [
            a.box[0].start,
            a.box[0].stop,
            a.box[1].start,
            a.box[1].stop,
            a.box[2].start,
            a.box[2].stop,
            a.colour_id,
            a.width_studs,
            a.depth_studs,
            _none_as(a.only_colour_id),
        ]
        for a in chosen
    ]
    return np.asarray(rows, np.int32).reshape(-1, 10)


def _owned_changes(stock: Stock, public_stock: Stock) -> NDArray[np.int64]:
    """The owned rectangular pieces whose count differs from the stock file's (rows as a ledger)."""
    changed = Counter({key: count for key, count in stock.have.items() if public_stock.have.get(key) != count})
    return ledger_rows(changed)


def _accent_record(
    inputs: dict[str, object], model: LegoModel, chosen: list[Accent], stock: Stock | None, public_stock: Stock
) -> FixtureRecord:
    with contextlib.redirect_stdout(io.StringIO()):
        accents.apply_accents(model, chosen, stock)
    output = _AccentOutput(
        piece_rows_with_notch(model.bricks),
        np.asarray([[z, y, x] for z, y, x, _ in model.accents], np.int32).reshape(-1, 3),
        [text for *_, text in model.accents],
    )
    after: dict[str, object] = {}
    if stock is not None:
        after = {"used": ledger_rows(stock.used), "owned": _owned_changes(stock, public_stock)}
    return FixtureRecord(ACCENTS_FUNCTION, inputs, after, output)


def _accent_case(golden_dir: Path, public_stock: Stock, model_name: str, variant: str) -> tuple[str, FixtureRecord]:
    """The accents on the finished pieces of the own L case of a model (robot: also with other fronts, no stock)."""
    l_case = f"{model_name}_{OWN_VARIANT}"
    context, bricks, _ = _passes_input(golden_dir, l_case, public_stock)
    stock = context.stock.fork() if context.stock is not None else None
    if stock is not None:
        stock.have = Counter(stock.have)  # fork shares `have` and `specials`; the accents change them
        stock.specials = Counter(stock.specials)
        for height, width, depth, colour, count in SPECIALS_EXTRA.tolist():
            stock.specials[(height, width, depth, colour, "")] += count
    with contextlib.redirect_stdout(io.StringIO()):
        finished = placement._swap_in_l_pieces(
            bricks,
            PassContext(context.grid, context.visible, context.base_layers, context.hang_min, stock),
            _margin(golden_dir, model_name),
            [],
        )
    options, _ = _golden_build(model_name)
    front = options.shape.front
    inputs: dict[str, object] = {"l_case": l_case}
    if variant in FRONT_VARIANTS:
        front = FRONT_VARIANTS[variant] or None
        inputs["front"] = FRONT_VARIANTS[variant]
    if variant == NO_STOCK_VARIANT:
        stock = None
        inputs["without_stock"] = True
    else:
        inputs["specials_extra"] = SPECIALS_EXTRA
    model = LegoModel(
        context.grid, list(finished), context.base_layers, None, _margin(golden_dir, model_name), [], front
    )
    chosen = _accent_list(model)
    inputs |= {"accents": _accent_rows(chosen), "notes": [accent.note for accent in chosen]}
    return f"accents_{model_name}" + (f"_{variant}" if variant != OWN_VARIANT else ""), _accent_record(
        inputs, model, chosen, stock, public_stock
    )


def _accent_jobs(golden_dir: Path, public_stock: Stock) -> list[Job[tuple[str, FixtureRecord]]]:
    variants = [(model, OWN_VARIANT) for model in GOLDEN_MODELS] + [
        (SKIP_MODEL, variant) for variant in (*FRONT_VARIANTS, NO_STOCK_VARIANT)
    ]
    return [(_accent_case, (golden_dir, public_stock, model, variant)) for model, variant in variants]


def cases(golden_dir: Path, public_stock: Stock) -> dict[str, FixtureRecord]:
    """Every case by name. golden_dir holds the golden packs and the tie_repair and anchor_merge packs."""
    records = run_jobs(_l_jobs(golden_dir, public_stock) + _accent_jobs(golden_dir, public_stock))
    return dict(records) | scene_cases()


def write_l_accent_fixtures(parity_data_dir: Path, golden_dir: Path, public_stock: Stock) -> Path:
    """Write parity_data_dir/l_accents/ (which must not exist yet) from the packs in golden_dir; returns that folder."""
    return write_records(parity_data_dir / L_ACCENTS_FOLDER_NAME, cases(golden_dir, public_stock))
