"""Synthetic layers, layers below and stocks of the layer packer fixtures (layer_packer_fixtures.py, P5.1).

The layers are built from seeded integer draws (`randint`) and blocks; colours are palette ids, WILD (255) marks a
hidden cell. A stock is built from counts directly, so its keys come in a chosen order (the tie rule of
`any_owned_colour` follows that order)."""

from collections import Counter
from typing import NamedTuple

import numpy as np
from numpy.typing import NDArray

from image_to_bricks.packing.layer_packer import WILD, LayerBelow, PackedRect, PackStyle, pack_layer_staggered
from image_to_bricks.stock import PieceKey, Stock, make_key

LAYER_SHAPE = (8, 11)  # [y, x] studs of the seeded layers: not a multiple of 2, 3 or 4 either way
FILLED_PERCENT = 85  # share of the cells of a seeded layer that are filled
PATCH_STUDS = (3, 4)  # [y, x] studs of the colour patches of a seeded layer
RED, BLUE, YELLOW, WHITE, BLACK, GREEN = 2, 4, 5, 1, 6, 10
PATCH_COLOURS = (RED, BLUE, YELLOW, WHITE)
PLATE, BRICK = 1, 3

type BoolLayer = NDArray[np.bool_]
type ColourLayer = NDArray[np.uint8]


class Layer(NamedTuple):
    """The cells and colours of one layer, [y, x]."""

    cells: BoolLayer
    colours: ColourLayer


def seeded_layer(seed: int, hidden_percent: int, shape: tuple[int, int] = LAYER_SHAPE) -> Layer:
    """Filled cells from integer draws, colours in patches of PATCH_STUDS (so pieces larger than 1 x 1 fit), and
    hidden_percent of the cells hidden (WILD)."""
    random_state = np.random.RandomState(seed)
    cells: BoolLayer = random_state.randint(0, 100, size=shape) < FILLED_PERCENT
    patch_rows = -(-shape[0] // PATCH_STUDS[0])
    patch_columns = -(-shape[1] // PATCH_STUDS[1])
    patches = random_state.randint(0, len(PATCH_COLOURS), size=(patch_rows, patch_columns))
    patch_colours = np.asarray(PATCH_COLOURS, np.uint8)[patches]
    colours: ColourLayer = np.repeat(np.repeat(patch_colours, PATCH_STUDS[0], 0), PATCH_STUDS[1], 1)[
        : shape[0], : shape[1]
    ].copy()
    hidden = random_state.randint(0, 100, size=shape) < hidden_percent
    colours[hidden] = WILD
    return Layer(cells, colours)


def full_layer(shape: tuple[int, int], colour: int) -> Layer:
    """Every cell filled, in one colour (WILD: every cell hidden)."""
    return Layer(np.ones(shape, np.bool_), np.full(shape, colour, np.uint8))


def strip_layer() -> Layer:
    """Free runs of 1 to 6 studs in rows and columns, so the thin-strip guard and the brick bond both act."""
    cells = np.zeros((9, 12), np.bool_)
    for length in range(1, 7):
        cells[length - 1, :length] = True  # rows of 1 .. 6 studs from the left
        cells[:length, 6 + length - 1] = True  # columns of 1 .. 6 studs from the top
    cells[7:9, :] = True  # two full rows: 2 studs deep everywhere
    return Layer(cells, np.full(cells.shape, BLUE, np.uint8))


def layer_below(packed: list[PackedRect], shape: tuple[int, int]) -> LayerBelow:
    """The LayerBelow of a packed layer: piece i covers its rectangle."""
    piece_ids = np.full(shape, -1, np.int32)
    for index, (x, y, width, depth, _) in enumerate(packed):
        piece_ids[y : y + depth, x : x + width] = index
    return LayerBelow(piece_ids, [(x, y, width, depth) for x, y, width, depth, _ in packed])


def packed_below(layer: Layer, style: PackStyle) -> LayerBelow:
    """A layer packed without stock, as the layer below another."""
    rows, columns = layer.cells.shape
    return layer_below(pack_layer_staggered(layer.cells, layer.colours, None, style), (rows, columns))


def make_stock(counts: list[tuple[int, int, int, int, int]], used: list[tuple[int, int, int, int, int]]) -> Stock:
    """A stock of (height, width, depth, colour, count) rows, keys in row order, and the pieces already used."""
    have: Counter[PieceKey] = Counter()
    for height, width, depth, colour, count in counts:
        have[make_key(height, width, depth, colour)] += count
    used_counts: Counter[PieceKey] = Counter()
    for height, width, depth, colour, count in used:
        used_counts[make_key(height, width, depth, colour)] += count
    return Stock(have, used_counts)


def small_stock() -> Stock:
    """Plates and bricks of the patch colours: standard sizes and sizes outside the standard list (2 x 6, 2 x 8,
    3 x 3, 1 x 6), two colours with equally many 2 x 2 plates (the first one wins), and a colour with a single piece."""
    return make_stock(
        [
            (PLATE, 4, 2, RED, 2),
            (PLATE, 2, 2, BLUE, 3),
            (PLATE, 2, 2, RED, 3),
            (PLATE, 6, 2, BLUE, 2),
            (PLATE, 8, 2, RED, 1),
            (PLATE, 3, 3, WHITE, 2),
            (PLATE, 1, 6, YELLOW, 1),
            (PLATE, 2, 1, YELLOW, 4),
            (PLATE, 1, 1, WHITE, 6),
            (PLATE, 4, 4, GREEN, 1),
            (BRICK, 4, 2, RED, 2),
            (BRICK, 2, 2, BLUE, 2),
            (BRICK, 2, 1, WHITE, 3),
        ],
        [],
    )


def used_stock() -> Stock:
    """small_stock with pieces already used: RED 2 x 2 used up, BLUE 2 x 2 over-used (negative free count), a used
    piece that is not owned, so that equal counts and exhausted colours come from the ledger of used pieces."""
    stock = small_stock()
    for height, width, depth, colour, count in (
        (PLATE, 2, 2, RED, 3),
        (PLATE, 2, 2, BLUE, 4),
        (PLATE, 2, 1, YELLOW, 4),
        (PLATE, 1, 6, YELLOW, 1),
        (PLATE, 3, 2, BLACK, 2),
    ):
        stock.take(height, width, depth, colour, count)
    return stock
