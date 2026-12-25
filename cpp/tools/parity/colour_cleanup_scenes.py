"""The scenes of the colour clean-up fixtures (colour_cleanup_fixtures.py): figures from text layers and seeded
figures from integer draws (`randint`), with palette ids, filled cells and surface cells, [z, y, x]."""

from typing import NamedTuple

import numpy as np
from numpy.typing import NDArray
from scipy.ndimage import binary_erosion

from image_to_bricks.colours.palette_matching import rgb_to_lab
from image_to_bricks.consts import LEGO_RGB

SEEDS = (0, 1, 2)
SEEDED_SHAPE = (6, 8, 9)  # [z, y, x] cells of the seeded figures
SEEDED_COLOUR_IDS = (1, 2, 3, 6, 7, 21)  # White, Red, Green, Black, Light Bluish Gray, Dark Azure
BLOCK_CELLS = 2  # the seeded colours are drawn per block of 2 x 2 x 2 cells, then speckled
SPECKLE_PERCENT = 20  # share of the cells that take another drawn colour
FILLED_PERCENT = 85  # share of the cells of the seeded figure's box that are filled
TRIM_ID = 21  # Dark Azure, the trim colour of the designed scenes
# Text layers: '.' = empty, '+' = filled but hidden (colour 0, not surface), a letter = a surface cell of that colour.
COLOUR_BY_LETTER = {
    "W": 1,  # White (neutral)
    "R": 2,  # Red
    "G": 3,  # Green
    "B": 4,  # Blue
    "K": 6,  # Black
    "L": 7,  # Light Bluish Gray (neutral)
    "S": 28,  # Sand Green (the colourful colour of lowest chroma: 13.53, the limit is 12)
    "A": 21,  # Dark Azure (trim)
}
HIDDEN = "+"

type BoolGrid = NDArray[np.bool_]
type Colours = NDArray[np.uint8]


class Scene(NamedTuple):
    """A designed figure: palette ids, filled cells and surface cells, [z, y, x]."""

    lego: Colours
    grid: BoolGrid
    surface: BoolGrid


def text_scene(*layers: tuple[str, ...]) -> Scene:
    """A scene from text layers (the lowest first), one string per row."""
    cells = np.array([[list(row) for row in layer] for layer in layers])
    lego = np.vectorize(lambda letter: COLOUR_BY_LETTER.get(letter, 0), otypes=[np.uint8])(cells)
    surface: BoolGrid = np.isin(cells, list(COLOUR_BY_LETTER))
    grid: BoolGrid = surface | (cells == HIDDEN)
    return Scene(lego, grid, surface)


def empty(shape: tuple[int, ...]) -> BoolGrid:
    """A grid of no cells."""
    return np.zeros(shape, np.bool_)


def outer_cells(grid: BoolGrid) -> BoolGrid:
    """The filled cells with an empty one among their 26 neighbours or on the grid's border: the surface."""
    surface: BoolGrid = grid & ~binary_erosion(grid, structure=np.ones((3, 3, 3), bool), border_value=0)
    return surface


def seeded_scene(seed: int) -> Scene:
    """A blob of filled cells whose outer cells are the surface, coloured in blocks with speckles."""
    random_state = np.random.RandomState(seed)
    grid: BoolGrid = random_state.randint(0, 100, size=SEEDED_SHAPE) < FILLED_PERCENT
    grid[:, :, 0] = False
    surface = outer_cells(grid)
    blocks = [(size + BLOCK_CELLS - 1) // BLOCK_CELLS for size in SEEDED_SHAPE]
    block_colours = random_state.randint(0, len(SEEDED_COLOUR_IDS), size=blocks)
    drawn = block_colours.repeat(BLOCK_CELLS, 0).repeat(BLOCK_CELLS, 1).repeat(BLOCK_CELLS, 2)
    drawn = drawn[: SEEDED_SHAPE[0], : SEEDED_SHAPE[1], : SEEDED_SHAPE[2]]
    speckles = random_state.randint(0, 100, size=SEEDED_SHAPE) < SPECKLE_PERCENT
    drawn = np.where(speckles, random_state.randint(0, len(SEEDED_COLOUR_IDS), size=SEEDED_SHAPE), drawn)
    lego: Colours = np.where(surface, np.asarray(SEEDED_COLOUR_IDS, np.uint8)[drawn], 0).astype(np.uint8)
    return Scene(lego, grid, surface)


def seeded_mask(seed: int, percent: int, within: BoolGrid) -> BoolGrid:
    """About `percent` % of the cells of `within`, drawn from the seed."""
    mask: BoolGrid = (np.random.RandomState(seed + 100).randint(0, 100, size=within.shape) < percent) & within
    return mask


def palette_lab() -> dict[int, NDArray[np.float32]]:
    """The palette in Lab as apply_automatic_colour_cleanup passes it to neutral_enclaves."""
    return {colour_id: rgb_to_lab(np.array([rgb]))[0] for colour_id, rgb in LEGO_RGB.items()}
