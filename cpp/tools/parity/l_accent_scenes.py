"""The hand-built and seeded scenes of the l_accents pack (l_accent_fixtures.py) and the row helpers both use.

A merge scene (`find_mergeable_footprint`) stores its pieces, the accent's size and colour: a corner where both
orientations fit (the order of Python's set of orientations decides), two footprints in different rows and columns,
an L piece that is never merged (the output is None).

An L block scene (`use_l_pieces`) stores seeded layers of small plates (rows x, y, z, width, depth, height, colour), the
grid's shape, the owned L pieces, hang_min and the skip boxes in grid coordinates; the ledger counts the pieces and owns
nothing else. It reaches what the golden models do not: a brick L replacing plates, gains above 1 and swaps the
stability check refuses."""

from collections import Counter
from collections.abc import Sequence
from typing import Any, NamedTuple

import numpy as np
from numpy.typing import NDArray
from parity.layer_packer_fixtures import ledger_rows
from parity.placement_fixtures import FixtureRecord
from parity.tie_repair_fixtures import piece_rows

from image_to_bricks.model import PlacedBrick
from image_to_bricks.packing import accent_merge, l_pieces
from image_to_bricks.stock import LKey, Stock

NONE_VALUE = -1  # a colour or an only colour that is None, in a row
MERGE_SCENE = "accent_merge_orientations"
MERGE_FUNCTION = "image_to_bricks.packing.accent_merge.find_mergeable_footprint"
L_SCENE_FUNCTION = "image_to_bricks.packing.l_pieces.use_l_pieces"
L_SCENE = "l_scene"
L_SCENE_SEED = 19  # a block scene where a brick L replaces plates, gains reach 5 and the stability check refuses swaps
L_SCENE_SHAPE = (6, 5, 5)  # layers, rows, columns
L_SCENE_HANG_MIN = 3
L_SCENE_COLOURS = (2, 4)
L_SCENE_OWNED = {l_pieces.PLATE_HEIGHT: 2, l_pieces.BRICK_HEIGHT: 1}  # owned L pieces per colour
HOLE_PERCENT = 15  # cells of a scene layer left empty
SECOND_COLOUR_PERCENT = 20


class _LSceneOutput(NamedTuple):
    """The pieces after the L pass on a block scene, the L pieces placed and the candidates."""

    pieces: NDArray[np.int32]
    placed: int
    candidates: NDArray[np.int32]


class _MergeOutput(NamedTuple):
    """The merged plate (one row, none when no merge) and the plates it replaces, in order."""

    plate: NDArray[np.int32]
    replaced: NDArray[np.int32]


def _none_as(value: int | None) -> int:
    return NONE_VALUE if value is None else value


def piece_rows_with_notch(bricks: Sequence[PlacedBrick]) -> NDArray[np.int32]:
    """Pieces as rows (x, y, z, width, depth, height, colour, notch)."""
    rows = [[b.x, b.y, b.z, b.w, b.d, b.h_plates, b.color, b.notch] for b in bricks]
    return np.asarray(rows, np.int32).reshape(-1, 8)


def _pieces_with_notch(rows: NDArray[Any]) -> list[PlacedBrick]:
    return [PlacedBrick(*(int(value) for value in row)) for row in np.asarray(rows).reshape(-1, 8).tolist()]


def _l_ledger_rows(counter: Counter[LKey]) -> NDArray[np.int64]:
    """An L ledger as rows (height, colour, count) in key order."""
    return np.asarray([[*key, count] for key, count in counter.items()], np.int64).reshape(-1, 3)


def _candidate_rows(candidates: Sequence[l_pieces.Candidate]) -> NDArray[np.int32]:
    rows = [[c.gain, c.z, c.h, c.x, c.y, c.notch, _none_as(c.colour), _none_as(c.visible_colour)] for c in candidates]
    return np.asarray(rows, np.int32).reshape(-1, 8)


def _with_extra_l(stock: Stock, rows: NDArray[np.int64]) -> Stock:
    """A copy of the stock that also owns the L pieces of the rows."""
    copy = stock.fork()
    copy.l_have = Counter(stock.l_have)
    for height, colour, count in rows.tolist():
        copy.l_have[(int(height), int(colour))] += int(count)
    return copy


def _everywhere(_z: int, _y: int, _x: int) -> bool:
    return True


def _merge_record(bricks: list[PlacedBrick], size: tuple[int, int], colour: int) -> FixtureRecord:
    """A merge over the whole grid; the output is None when there is none."""
    width, depth = size
    merge = accent_merge.find_mergeable_footprint(bricks, width, depth, colour, _everywhere)
    output = (
        _MergeOutput(piece_rows_with_notch([merge.plate]), piece_rows_with_notch(merge.replaced))
        if merge is not None
        else None
    )
    inputs: dict[str, object] = {
        "pieces": piece_rows_with_notch(bricks),
        "width": width,
        "depth": depth,
        "colour": colour,
    }
    return FixtureRecord(MERGE_FUNCTION, inputs, {}, output)


def _merge_scenes() -> dict[str, FixtureRecord]:
    """Three 1x1 plates in a corner: a 1x2 and a 2x1 accent both fit there, so the set order of the orientations
    decides; a fourth plate of another colour is left alone. Two 2x1 footprints that start in different rows and
    columns: the corners are tried row by row. An L piece with a 1x1 plate in its notch: an L piece is never merged."""
    corner = [
        PlacedBrick(0, 0, 0, 1, 1, 1, 2),
        PlacedBrick(1, 0, 0, 1, 1, 1, 2),
        PlacedBrick(0, 1, 0, 1, 1, 1, 2),
        PlacedBrick(1, 1, 0, 1, 1, 1, 4),
    ]
    rows = [
        PlacedBrick(1, 0, 0, 1, 1, 1, 2),
        PlacedBrick(2, 0, 0, 1, 1, 1, 2),
        PlacedBrick(0, 1, 0, 1, 1, 1, 2),
        PlacedBrick(1, 1, 0, 1, 1, 1, 2),
    ]
    with_l = [PlacedBrick(0, 0, 0, 2, 2, 1, 2, 3), PlacedBrick(1, 1, 0, 1, 1, 1, 2)]
    return {
        f"{MERGE_SCENE}_1x2": _merge_record(corner, (1, 2), 2),
        f"{MERGE_SCENE}_2x1": _merge_record(corner, (2, 1), 2),
        "accent_merge_row_order": _merge_record(rows, (2, 1), 2),
        "accent_merge_l_piece": _merge_record(with_l, (2, 2), 2),
    }


def _block_scene() -> list[PlacedBrick]:
    """Random layers of 1x1, 2x1 and 1x2 plates with holes (seed L_SCENE_SEED), mostly of the first colour."""
    random = np.random.RandomState(L_SCENE_SEED)
    layers, rows, columns = L_SCENE_SHAPE
    bricks: list[PlacedBrick] = []
    for z in range(layers):
        taken = np.zeros((rows, columns), bool)
        holes = random.randint(0, 100, size=(rows, columns)) < HOLE_PERCENT
        for y in range(rows):
            for x in range(columns):
                if taken[y, x] or holes[y, x]:
                    continue
                width, depth = ((1, 1), (2, 1), (1, 2))[int(random.randint(0, 3))]
                if x + width > columns or y + depth > rows or (taken | holes)[y : y + depth, x : x + width].any():
                    width, depth = 1, 1
                taken[y : y + depth, x : x + width] = True
                colour = L_SCENE_COLOURS[int(random.randint(0, 100) < SECOND_COLOUR_PERCENT)]
                bricks.append(PlacedBrick(x, y, z, width, depth, 1, colour))
    return bricks


def _l_scene_record(bricks: list[PlacedBrick], skip: tuple[l_pieces.Box, ...]) -> FixtureRecord:
    """The L pass on the block scene with every scene colour owned as L pieces (a fresh ledger: nothing else owned)."""
    l_rows = np.asarray(
        [[height, colour, count] for colour in L_SCENE_COLOURS for height, count in L_SCENE_OWNED.items()], np.int64
    )
    stock = _with_extra_l(Stock().recount(bricks), l_rows)
    grid = np.zeros(L_SCENE_SHAPE, bool)  # the cells the pieces cover
    for b in bricks:
        grid[b.z : b.z + b.h_plates, b.y : b.y + b.d, b.x : b.x + b.w] = True
    options = l_pieces.LOptions(0, L_SCENE_HANG_MIN, skip, verbose=False)
    candidates = l_pieces.find_candidates(bricks, grid, None, stock.fork(), skip)
    result, placed = l_pieces.use_l_pieces(bricks, grid, None, stock, options)
    inputs: dict[str, object] = {
        "pieces": piece_rows(bricks),
        "shape": list(L_SCENE_SHAPE),
        "l_have": l_rows,
        "hang_min": L_SCENE_HANG_MIN,
    }
    if skip:
        inputs["skip"] = np.asarray(
            [[box.z0, box.z1, box.y0, box.y1, box.x0, box.x1] for box in skip], np.int32
        ).reshape(-1, 6)
    output = _LSceneOutput(piece_rows_with_notch(result), placed, _candidate_rows(candidates))
    after: dict[str, object] = {"used": ledger_rows(stock.used), "l_used": _l_ledger_rows(stock.l_used)}
    return FixtureRecord(L_SCENE_FUNCTION, inputs, after, output)


def _l_scenes() -> dict[str, FixtureRecord]:
    """The block scene, and again with a skip box just right of its first L piece (that box does not touch it)."""
    bricks = _block_scene()
    record = _l_scene_record(bricks, ())
    output = record.output
    if not isinstance(output, _LSceneOutput):
        raise AssertionError("an L scene record holds an L scene output")
    first = next(piece for piece in _pieces_with_notch(output.pieces) if piece.notch >= 0)
    right = first.x + l_pieces.L_BOX
    box = l_pieces.Box(first.z, first.z + first.h_plates, first.y, first.y + l_pieces.L_BOX, right, right + 1)
    return {L_SCENE: record, f"{L_SCENE}_skip_beside": _l_scene_record(bricks, (box,))}


def scene_cases() -> dict[str, FixtureRecord]:
    """The merge scenes and the L block scenes by name."""
    return _merge_scenes() | _l_scenes()
