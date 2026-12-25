"""Parity fixtures of the C++ colour clean-up (`itb::colours`, P4.3b): small synthetic grids and what
image_to_bricks/colours/color_cleanup.py (`despeckle`, `neutral_enclaves`, `dark_enclaves`), trim_snap.py (`snap_all`,
`clear_strays`) and surface_cleanup.py (`smooth_lego_colors`, `absorb_small_color_regions_3d`,
`recolour_from_neighbours`, `apply_color_overrides`, `trim_ring_mask`, `apply_automatic_colour_cleanup`,
`snap_trim_to_rings`) make of them. The golden builds run every rule, but each on one figure only, so these cases show
every rule and branch: majorities and shares exactly on their limit and one cell short, regions of exactly the size
limit and one cell more, ties between equally common colours, trim rings found in the second busiest layer, snapped
rings exactly the most layers away and one layer further, part areas exactly in the similarity ratio, trim apart from
the body, and locked, painted and accent cells.

Each case `<case>` of `cpp/tests/parity_data/colour_cleanup/cases.json` is in the stage-file form of
stage_encoding.py, with its arrays in the blob files next to it; "function" names the Python function. The grids are
built from text layers or from seeded integer draws (`randint`), and every decision of the rules compares counts: no
float that depends on the platform reaches an output, so the fixtures are the same on every platform.
make_stage_fixtures.py writes them, so `--check` finds stale ones."""

import contextlib
import os
from collections.abc import Callable
from pathlib import Path
from typing import NamedTuple

import numpy as np
from parity.colour_cleanup_scenes import (
    SEEDS,
    TRIM_ID,
    BoolGrid,
    Scene,
    empty,
    outer_cells,
    palette_lab,
    seeded_mask,
    seeded_scene,
    text_scene,
)
from parity.fixture_pack import FixturePackWriter
from parity.stage_encoding import FixtureEncoder

from image_to_bricks.colours import color_cleanup, surface_cleanup, trim_snap
from image_to_bricks.options import Accent, Box, ColourOptions, Paint

COLOUR_CLEANUP_FOLDER_NAME = "colour_cleanup"
WHOLE_GRID: Box = (slice(0, 99), slice(0, 99), slice(0, 99))

BOOT_CELLS = 3  # a boot of the snap scenes is 3 x 3 cells wide...
BOOT_LAYERS = 12  # ...and 12 layers high
RIGHT_BOOT_COLUMN = 5  # the right boot's first column; the left boot starts at 0
BOOTS_WIDTH = RIGHT_BOOT_COLUMN + BOOT_CELLS


class _Record(NamedTuple):
    function: str
    inputs: dict[str, object]
    output: object


# smooth_lego_colors ------------------------------------------------------------------------------------------------


def _smooth_record(scene: Scene, iters: int, majority: int) -> _Record:
    output = surface_cleanup.smooth_lego_colors(scene.lego, scene.surface, iters, majority)
    inputs = {"lego": scene.lego, "grid": scene.surface, "iters": iters, "majority": majority}
    return _Record("image_to_bricks.colours.surface_cleanup.smooth_lego_colors", inputs, output)


SURROUNDED = (".G.", "GRG", ".G.")  # four of four face neighbours are Green
TIED_NEIGHBOURS = (
    ".B.",
    ".R.",
    ".G.",
)  # Blue at -y, Green at +y: the face order counts Blue first, the vote order Green
OUTSIDE_GRID_NEIGHBOURS = (".+.", "+R+", ".G.")  # hidden cells do not vote


def _smooth_cases() -> dict[str, _Record]:
    cases = {
        "majority_reached": _smooth_record(text_scene(SURROUNDED), 1, 4),
        "majority_one_short": _smooth_record(text_scene(SURROUNDED), 1, 5),
        "tie_takes_the_first_face_step": _smooth_record(text_scene(TIED_NEIGHBOURS), 1, 1),
        "hidden_cells_do_not_vote": _smooth_record(text_scene(OUTSIDE_GRID_NEIGHBOURS), 1, 1),
        "no_iterations": _smooth_record(text_scene(SURROUNDED), 0, 1),
        "votes_above_and_below": _smooth_record(
            text_scene(("...", ".G.", "..."), (".B.", "BRB", "..."), ("...", ".G.", "...")), 1, 2
        ),
    }
    for seed in SEEDS:
        for iters, majority in ((1, 4), (2, 4), (2, 5), (3, 3)):
            cases[f"seed_{seed}_iters_{iters}_majority_{majority}"] = _smooth_record(
                seeded_scene(seed), iters, majority
            )
    return cases


# absorb_small_color_regions_3d -----------------------------------------------------------------------------------


def _absorb_record(scene: Scene, min_region_size: int, connectivity: int = 1) -> _Record:
    output = surface_cleanup.absorb_small_color_regions_3d(scene.lego, scene.surface, min_region_size, connectivity)
    inputs = {
        "lego": scene.lego,
        "grid": scene.surface,
        "min_region_size": min_region_size,
        "connectivity": connectivity,
    }
    return _Record("image_to_bricks.colours.surface_cleanup.absorb_small_color_regions_3d", inputs, output)


TWO_RED_IN_GREEN = ("GGGG", "GRRG", "GGGG")
TIED_BORDER = ("GGBB", "GRRB", "GGBB")  # border: 5 Green, 5 Blue -> the smaller id (Green)
LONE_REGION = ("....", ".RR.", "....")
DIAGONAL_TWIN = ("RG.", "GRG", ".G.")  # face-connected: two regions; 26-connected: one


def _absorb_cases() -> dict[str, _Record]:
    cases = {
        "region_of_the_limit_stays": _absorb_record(text_scene(TWO_RED_IN_GREEN), 2),
        "region_one_under_the_limit": _absorb_record(text_scene(TWO_RED_IN_GREEN), 3),
        "tie_takes_the_smaller_id": _absorb_record(text_scene(TIED_BORDER), 3),
        "no_border_stays": _absorb_record(text_scene(LONE_REGION), 3),
        "diagonal_twin_face_connected": _absorb_record(text_scene(DIAGONAL_TWIN), 2),
        "diagonal_twin_26_connected": _absorb_record(text_scene(DIAGONAL_TWIN), 2, 2),
        "decisions_read_the_colours_before": _absorb_record(text_scene(("GRB", "GRB", "GGG")), 3),
    }
    for seed in SEEDS:
        for limit in (2, 3, 5):
            cases[f"seed_{seed}_limit_{limit}"] = _absorb_record(seeded_scene(seed), limit)
        cases[f"seed_{seed}_limit_3_26_connected"] = _absorb_record(seeded_scene(seed), 3, 2)
    return cases


# recolour_from_neighbours ----------------------------------------------------------------------------------------


def _recolour_record(scene: Scene, mask: BoolGrid, avoid: set[int]) -> _Record:
    output = surface_cleanup.recolour_from_neighbours(scene.lego, scene.surface, mask, avoid)
    inputs = {"lego": scene.lego, "valid": scene.surface, "mask": mask, "avoid": avoid}
    return _Record("image_to_bricks.colours.surface_cleanup.recolour_from_neighbours", inputs, output)


def _centre_mask(scene: Scene) -> BoolGrid:
    mask = empty(scene.lego.shape)
    mask[0, 1, 1] = True
    return mask


def _recolour_cases() -> dict[str, _Record]:
    tied = text_scene(TIED_NEIGHBOURS)
    avoided = text_scene((".B.", "GAG", ".A."))
    masked_neighbours = text_scene((".G.", "BRB", ".A."))
    masked = _centre_mask(masked_neighbours)
    masked[0, 1, 0] = True
    cases = {
        "tie_takes_the_first_vote_step": _recolour_record(tied, _centre_mask(tied), set()),
        "avoided_colours_do_not_vote": _recolour_record(avoided, _centre_mask(avoided), {TRIM_ID, 4}),
        "masked_neighbours_do_not_vote": _recolour_record(masked_neighbours, masked, set()),
        "no_votes_keep_the_colour": _recolour_record(
            text_scene(OUTSIDE_GRID_NEIGHBOURS), _centre_mask(text_scene(SURROUNDED)), {3}
        ),
    }
    for seed in SEEDS:
        scene = seeded_scene(seed)
        cases[f"seed_{seed}"] = _recolour_record(scene, seeded_mask(seed, 30, scene.surface), {TRIM_ID})
        cases[f"seed_{seed}_mask_off_the_surface"] = _recolour_record(scene, seeded_mask(seed, 30, scene.grid), set())
    return cases


# apply_color_overrides -------------------------------------------------------------------------------------------


def _overrides_record(scene: Scene, aliases: dict[int, int]) -> _Record:
    output = surface_cleanup.apply_color_overrides(scene.lego, scene.grid, aliases)
    inputs = {"lego": scene.lego, "grid": scene.grid, "global_overrides": aliases}
    return _Record("image_to_bricks.colours.surface_cleanup.apply_color_overrides", inputs, output)


def _overrides_cases() -> dict[str, _Record]:
    scene = text_scene(("RGB", "WKA", "+.R"))
    outside = scene.lego.copy()
    outside[0, 2, 1] = 2  # a colour on an empty cell stays
    return {
        "no_alias": _overrides_record(scene, {}),
        "chained_aliases": _overrides_record(scene, {2: 3, 3: 4}),
        "aliases_in_the_other_order": _overrides_record(scene, {3: 4, 2: 3}),
        "empty_cells_keep_their_colour": _overrides_record(Scene(outside, scene.grid, scene.surface), {2: 5}),
        **{f"seed_{seed}": _overrides_record(seeded_scene(seed), {2: 3, 6: 2}) for seed in SEEDS},
    }


# trim_ring_mask ----------------------------------------------------------------------------------------------------


def _trim_ring_record(scene: Scene, trim_ids: list[int], min_fraction: float, min_cells: int) -> _Record:
    output = surface_cleanup.trim_ring_mask(scene.lego, scene.grid, trim_ids, min_fraction, min_cells)
    inputs = {
        "lego": scene.lego,
        "grid": scene.grid,
        "trim_ids": trim_ids,
        "min_fraction": min_fraction,
        "min_cells": min_cells,
    }
    return _Record("image_to_bricks.colours.surface_cleanup.trim_ring_mask", inputs, output)


SQUARE = ("RRRR", "R++R", "R++R", "RRRR")  # outline of 12 cells around a hidden core
TRIM_OF_THREE = ("AAAR", "R++R", "R++R", "RRRR")
TRIM_OF_TWO = ("AARR", "R++R", "R++R", "RRRR")
WIDE_WITH_FOUR_TRIM = ("AAAARR", "R++++R", "R++++R", "R++++R", "R++++R", "RRRRRR")


def _padded(layer: tuple[str, ...], rows: int, columns: int) -> tuple[str, ...]:
    """A text layer padded with empty cells to rows x columns."""
    return tuple(row.ljust(columns, ".") for row in layer) + ("." * columns,) * (rows - len(layer))


def _trim_ring_cases() -> dict[str, _Record]:
    brim = text_scene(WIDE_WITH_FOUR_TRIM, _padded(TRIM_OF_THREE, 6, 6))  # 4 of 20 fail, 3 of 12 pass one layer up
    two_parts = text_scene(("AARRR.RRRA", "RR++R.R++A", "RRRRR.RRRA"))  # a trim cluster on each part
    cases = {
        "coverage_exactly_the_fraction": _trim_ring_record(text_scene(TRIM_OF_THREE), [TRIM_ID], 0.25, 2),
        "coverage_one_cell_short": _trim_ring_record(text_scene(TRIM_OF_TWO), [TRIM_ID], 0.25, 2),
        "cluster_under_min_cells": _trim_ring_record(text_scene(TRIM_OF_THREE), [TRIM_ID], 0.25, 4),
        "busiest_layer_fails_the_next_passes": _trim_ring_record(brim, [TRIM_ID], 0.25, 3),
        "equal_layers_take_the_lower": _trim_ring_record(text_scene(TRIM_OF_THREE, TRIM_OF_THREE), [TRIM_ID], 0.25, 3),
        "tied_parts_take_the_first_label": _trim_ring_record(text_scene(("RA..", "..AR")), [TRIM_ID], 0.5, 1),
        "two_trim_colours_and_a_repeat": _trim_ring_record(
            text_scene(TRIM_OF_THREE, ("RRRR", "R++R", "R++R", "GGGR")), [TRIM_ID, 3, TRIM_ID], 0.25, 2
        ),
        "absent_trim_colour": _trim_ring_record(text_scene(SQUARE), [4], 0.15, 4),
        "two_clusters_one_ring_each": _trim_ring_record(two_parts, [TRIM_ID], 0.15, 2),
    }
    for seed in SEEDS:
        cases[f"seed_{seed}"] = _trim_ring_record(seeded_scene(seed), [TRIM_ID, 2], 0.15, 4)
        cases[f"seed_{seed}_small_limits"] = _trim_ring_record(seeded_scene(seed), [TRIM_ID, 7], 0.05, 1)
    return cases


# despeckle -------------------------------------------------------------------------------------------------------


def _despeckle_record(scene: Scene, locked: BoolGrid, max_cells: int) -> _Record:
    output = color_cleanup.despeckle(scene.lego, scene.surface, locked, max_cells)
    inputs = {"lego": scene.lego, "surface": scene.surface, "locked": locked, "max_cells": max_cells}
    return _Record("image_to_bricks.colours.color_cleanup.despeckle", inputs, output)


LONE_CELL = ("GGG", "GRG", "GGG")
LONE_PAIR = ("GGGG", "GRRG", "GGGG")
EDGE_CELL = ("...", "+R+", ".G.")  # one surface neighbour: an edge, not a speckle
TIED_AROUND = ("GBG", "GRG", "GBG")  # around in C order: Blue, Green, Green, Blue -> Blue
# The Red cell turns Blue first (lower id), so the Blue pair then has a Blue neighbour and is no lone patch.
READ_AS_CHANGED = ("GGGBB", "GBBRB", "GGGBB")
# Pass 1: the Red cell turns Green (tie, the first in C order) and joins two lone Green cells, which see Green around
# them and stay; pass 2: the three Green cells are one lone patch and turn Blue.
SECOND_PASS = ("BGBB", "BRGB", "BBBB")


def _despeckle_cases() -> dict[str, _Record]:
    lone = text_scene(LONE_CELL)
    locked = empty(lone.lego.shape)
    locked[0, 1, 1] = True
    cases = {
        "lone_cell": _despeckle_record(lone, empty(lone.lego.shape), 1),
        "pair_of_the_limit": _despeckle_record(text_scene(LONE_PAIR), empty((1, 3, 4)), 2),
        "pair_over_the_limit": _despeckle_record(text_scene(LONE_PAIR), empty((1, 3, 4)), 1),
        "edge_cell_stays": _despeckle_record(text_scene(EDGE_CELL), empty((1, 3, 3)), 1),
        "locked_cell_stays": _despeckle_record(lone, locked, 1),
        "tie_takes_the_first_in_c_order": _despeckle_record(text_scene(TIED_AROUND), empty((1, 3, 3)), 1),
        "later_patches_read_the_changed_colours": _despeckle_record(text_scene(READ_AS_CHANGED), empty((1, 3, 5)), 2),
        "second_pass": _despeckle_record(text_scene(SECOND_PASS), empty((1, 3, 4)), 3),
        "layer_without_surface": _despeckle_record(text_scene(("+++",), ("GRG",)), empty((2, 1, 3)), 1),
    }
    for seed in SEEDS:
        scene = seeded_scene(seed)
        for limit in (1, 2, 4):
            cases[f"seed_{seed}_limit_{limit}"] = _despeckle_record(scene, seeded_mask(seed, 5, scene.surface), limit)
    return cases


# neutral_enclaves ------------------------------------------------------------------------------------------------


def _neutral_record(scene: Scene, locked: BoolGrid) -> _Record:
    lab = palette_lab()
    output = color_cleanup.neutral_enclaves(scene.lego, scene.surface, locked, lab)
    inputs = {"lego": scene.lego, "surface": scene.surface, "locked": locked, "palette_lab": lab}
    return _Record("image_to_bricks.colours.color_cleanup.neutral_enclaves", inputs, output)


NINE_OF_TEN_COLOURFUL = ("RRRR", "RWWR", "RRRK")  # border of 10 cells, 9 colourful: share exactly 0.9
EIGHT_OF_TEN_COLOURFUL = ("RRRR", "RWWR", "RRKK")
BLACK_ENCLAVE = ("RRR", "RKR", "RRR")  # Black is not a neutral enclave
GREY_IN_TWO_COLOURS = ("RRGG", "RLLG", "RRGG")  # each cell takes the nearest colourful cell


def _neutral_cases() -> dict[str, _Record]:
    exact = text_scene(NINE_OF_TEN_COLOURFUL)
    locked = empty(exact.lego.shape)
    locked[0, 1, 2] = True
    cases = {
        "border_share_exactly_the_limit": _neutral_record(exact, empty(exact.lego.shape)),
        "border_share_under_the_limit": _neutral_record(text_scene(EIGHT_OF_TEN_COLOURFUL), empty((1, 3, 4))),
        "locked_region_stays": _neutral_record(exact, locked),
        "black_is_no_enclave": _neutral_record(text_scene(BLACK_ENCLAVE), empty((1, 3, 3))),
        "sand_green_is_no_enclave": _neutral_record(text_scene(("RRR", "RSR", "RRR")), empty((1, 3, 3))),
        "sand_green_border_is_colourful": _neutral_record(text_scene(("SSS", "SWS", "SSS")), empty((1, 3, 3))),
        "no_border_stays": _neutral_record(text_scene(("WW",)), empty((1, 1, 2))),
        "nearest_colourful_cells": _neutral_record(text_scene(GREY_IN_TWO_COLOURS), empty((1, 3, 4))),
        "border_through_the_layers": _neutral_record(
            text_scene(("RRR", "RRR", "RRR"), ("RRR", "RWR", "RRK"), ("RRR", "RRR", "RRK")), empty((3, 3, 3))
        ),
    }
    for seed in SEEDS:
        scene = seeded_scene(seed)
        cases[f"seed_{seed}"] = _neutral_record(scene, seeded_mask(seed, 5, scene.surface))
    return cases


# dark_enclaves ---------------------------------------------------------------------------------------------------


def _dark_record(scene: Scene, locked: BoolGrid, max_cells: int, hand_painted: BoolGrid | None) -> _Record:
    output = color_cleanup.dark_enclaves(scene.lego, scene.surface, locked, max_cells, hand_painted)
    inputs = {
        "lego": scene.lego,
        "surface": scene.surface,
        "locked": locked,
        "max_cells": max_cells,
        "hand_painted": hand_painted,
    }
    return _Record("image_to_bricks.colours.color_cleanup.dark_enclaves", inputs, output)


SEVEN_OF_TEN_BLACK = (".KKKG.", "KRRRRK", ".KKGG.")  # border of 10 face neighbours, 7 Black: exactly 0.7
SIX_OF_TEN_BLACK = (".KKGG.", "KRRRRK", ".KKGG.")


def _dark_cases() -> dict[str, _Record]:
    exact = text_scene(SEVEN_OF_TEN_BLACK)
    nothing = empty(exact.lego.shape)
    painted_around = nothing.copy()
    painted_around[0, 0, 1] = True
    locked_green = nothing.copy()
    locked_green[0, 2, 3] = locked_green[0, 2, 4] = True  # two Green border cells drop out: 7 of 8
    six = text_scene(SIX_OF_TEN_BLACK)
    locked_region = nothing.copy()
    locked_region[0, 1, 2] = True
    cases = {
        "border_share_exactly_the_limit": _dark_record(exact, nothing, 4, None),
        "border_share_under_the_limit": _dark_record(six, nothing, 4, None),
        "region_over_the_size_limit": _dark_record(exact, nothing, 3, nothing),
        "painted_cell_around": _dark_record(exact, nothing, 4, painted_around),
        "locked_border_cells_do_not_count": _dark_record(six, locked_green, 4, nothing),
        "locked_cell_in_the_region": _dark_record(exact, locked_region, 4, nothing),
        "hidden_cells_around_do_not_count": _dark_record(text_scene(("K+K", "+R+", "KKK")), empty((1, 3, 3)), 1, None),
    }
    for seed in SEEDS:
        scene = seeded_scene(seed)
        painted = seeded_mask(seed, 3, scene.grid)
        for limit in (2, 5):
            cases[f"seed_{seed}_limit_{limit}"] = _dark_record(
                scene, seeded_mask(seed, 5, scene.surface), limit, painted
            )
        cases[f"seed_{seed}_unpainted"] = _dark_record(scene, empty(scene.lego.shape), 8, None)
    return cases


# snap_all, clear_strays, snap_trim_to_rings ----------------------------------------------------------------------


def _boots(ring_layer: int, trim_layer: int, right_rows: int = BOOT_CELLS, *, joined: bool = True) -> Scene:
    """Two boots (columns of 3 x 3 cells, the right one `right_rows` x 3) side by side, joined at the top layer when
    `joined`. The left boot has a full trim ring in ring_layer, the right one two trim cells in trim_layer."""
    lego = np.zeros((BOOT_LAYERS, BOOT_CELLS, BOOTS_WIDTH), np.uint8)
    grid = empty(lego.shape)
    grid[:, :, :BOOT_CELLS] = True
    grid[:, :right_rows, RIGHT_BOOT_COLUMN:] = True
    if joined:
        grid[-1] = True
    surface = outer_cells(grid)
    lego[surface] = 2
    _ring_left_boot(Scene(lego, grid, surface), ring_layer)
    lego[trim_layer, 0, RIGHT_BOOT_COLUMN : RIGHT_BOOT_COLUMN + 2] = TRIM_ID
    return Scene(lego, grid, surface)


def _ring_left_boot(scene: Scene, layer: int) -> None:
    """Every surface cell of the left boot in `layer` becomes trim."""
    scene.lego[layer, :, :BOOT_CELLS][scene.surface[layer, :, :BOOT_CELLS]] = TRIM_ID


def _floating_trim(ring_layer: int, trim_layer: int) -> Scene:
    """The boots, not joined, with the right boot's trim on a piece hanging above it (a gap of one layer)."""
    scene = _boots(ring_layer, trim_layer, joined=False)
    grid = scene.grid.copy()
    grid[trim_layer - 1, :, RIGHT_BOOT_COLUMN:] = False
    surface = outer_cells(grid)
    lego = np.where(surface, np.where(scene.lego == TRIM_ID, TRIM_ID, 2), 0).astype(np.uint8)
    return Scene(lego, grid, surface)


def _trim_of(scene: Scene) -> surface_cleanup.TrimRings:
    return surface_cleanup.trim_ring_mask(scene.lego, scene.grid, [TRIM_ID], 0.15, surface_cleanup.TRIM_MIN_CELLS)


def _snap_all_record(scene: Scene, options: trim_snap.SnapOptions) -> _Record:
    trim = _trim_of(scene)
    output = trim_snap.snap_all(scene.lego, scene.grid, scene.surface, trim, options)
    inputs = {"lego": scene.lego, "valid": scene.grid, "surface": scene.surface, "trim": trim, "options": options}
    return _Record("image_to_bricks.colours.trim_snap.snap_all", inputs, output)


def _snap_options(max_layers: int, min_area_ratio: float = 0.65) -> trim_snap.SnapOptions:
    return trim_snap.SnapOptions(max_layers=max_layers, min_area_ratio=min_area_ratio)


def _snap_all_cases() -> dict[str, _Record]:
    two_rings = _boots(2, 6)
    _ring_left_boot(two_rings, 10)  # rings in layers 2 and 10, both 4 layers from the trim
    return {
        "gap_of_the_limit": _snap_all_record(_boots(2, 6), _snap_options(4)),
        "gap_over_the_limit": _snap_all_record(_boots(2, 6), _snap_options(3)),
        "trim_below_the_ring": _snap_all_record(_boots(7, 4), _snap_options(4)),
        "equal_gaps_take_the_lower_ring": _snap_all_record(two_rings, _snap_options(4)),
        "area_ratio_exactly_the_limit": _snap_all_record(_boots(2, 6, right_rows=2), _snap_options(6, 6 / 9)),
        "area_ratio_under_the_limit": _snap_all_record(_boots(2, 6, right_rows=2), _snap_options(6, 0.7)),
        "no_size_check": _snap_all_record(_boots(2, 6, right_rows=1), _snap_options(6, 0.0)),
        "trim_apart_from_the_body": _snap_all_record(_floating_trim(2, 6), _snap_options(6)),
        "no_ring_to_snap_to": _snap_all_record(_without_ring(_boots(2, 6)), _snap_options(6)),
        **{f"seed_{seed}": _snap_all_record(seeded_scene(seed), _snap_options(4)) for seed in SEEDS},
    }


def _without_ring(scene: Scene) -> Scene:
    lego = scene.lego.copy()
    lego[2][lego[2] == TRIM_ID] = 2
    return Scene(lego, scene.grid, scene.surface)


def _clear_strays_record(scene: Scene, trim: surface_cleanup.TrimRings) -> _Record:
    output = trim_snap.clear_strays(scene.lego, scene.surface, trim)
    inputs = {"lego": scene.lego, "surface": scene.surface, "trim": trim}
    return _Record("image_to_bricks.colours.trim_snap.clear_strays", inputs, output)


def _clear_strays_cases() -> dict[str, _Record]:
    boots = _boots(2, 6)
    seeded = {f"seed_{seed}": _clear_strays_record(seeded_scene(seed), _trim_of(seeded_scene(seed))) for seed in SEEDS}
    return {"boots": _clear_strays_record(boots, _trim_of(boots)), "no_trim": _clear_strays_record(boots, {})} | seeded


def _snap_trim_record(scene: Scene, colour: ColourOptions) -> _Record:
    trim = _trim_of(scene)
    output = surface_cleanup.snap_trim_to_rings(scene.lego, scene.grid, scene.surface, trim, colour)
    inputs = {"lego": scene.lego, "grid": scene.grid, "surface": scene.surface, "trim": trim, "colour": colour}
    return _Record("image_to_bricks.colours.surface_cleanup.snap_trim_to_rings", inputs, output)


def _snap_trim_cases() -> dict[str, _Record]:
    colour = ColourOptions(trim_colour_ids=[TRIM_ID], trim_snap_layers=4)
    return {
        "boots": _snap_trim_record(_boots(2, 6), colour),
        "boots_too_far": _snap_trim_record(_boots(2, 7), colour),
        **{f"seed_{seed}": _snap_trim_record(seeded_scene(seed), colour) for seed in SEEDS},
    }


# apply_automatic_colour_cleanup ----------------------------------------------------------------------------------


def _automatic_record(scene: Scene, trim_ids: list[int], colour: ColourOptions) -> _Record:
    output = surface_cleanup.apply_automatic_colour_cleanup(scene.lego, scene.surface, trim_ids, colour)
    inputs = {"lego": scene.lego, "surface": scene.surface, "trim_ids": trim_ids, "colour": colour}
    return _Record("image_to_bricks.colours.surface_cleanup.apply_automatic_colour_cleanup", inputs, output)


def _automatic_settings() -> dict[str, ColourOptions]:
    paint_box: Box = (slice(1, 3), slice(-4, 99), slice(2, 5))
    accent_box: Box = (slice(0, 2), slice(0, 3), slice(-3, -1))
    every_rule = ColourOptions(despeckle_max_cells=2, neutral_enclaves=True, dark_enclave_max_cells=5)
    return {
        "nothing": ColourOptions(),
        "despeckle": ColourOptions(despeckle_max_cells=2),
        "neutral_enclaves": ColourOptions(neutral_enclaves=True),
        "dark_enclaves": ColourOptions(dark_enclave_max_cells=5),
        "every_rule": every_rule,
        "every_rule_with_boxes": ColourOptions(
            despeckle_max_cells=2,
            neutral_enclaves=True,
            dark_enclave_max_cells=5,
            paints=[Paint(paint_box, 1, is_deep=False)],
            accents=[Accent(accent_box, 25, 1, 1, "buckle", None)],
        ),
        "every_rule_painted_everywhere": ColourOptions(
            despeckle_max_cells=2, dark_enclave_max_cells=5, paints=[Paint(WHOLE_GRID, 6, is_deep=True)]
        ),
    }


def _automatic_cases() -> dict[str, _Record]:
    cases: dict[str, _Record] = {}
    for seed in SEEDS:
        for name, settings in _automatic_settings().items():
            cases[f"seed_{seed}_{name}"] = _automatic_record(seeded_scene(seed), [TRIM_ID], settings)
    cases["trim_cells_are_locked"] = _automatic_record(text_scene(LONE_CELL), [2], ColourOptions(despeckle_max_cells=1))
    return cases


def cases() -> dict[str, _Record]:
    """Every case by name; the name starts with the ported function."""
    cases_by_function: dict[str, Callable[[], dict[str, _Record]]] = {
        "smooth_lego_colors": _smooth_cases,
        "absorb_small_color_regions_3d": _absorb_cases,
        "recolour_from_neighbours": _recolour_cases,
        "apply_color_overrides": _overrides_cases,
        "trim_ring_mask": _trim_ring_cases,
        "despeckle": _despeckle_cases,
        "neutral_enclaves": _neutral_cases,
        "dark_enclaves": _dark_cases,
        "snap_all": _snap_all_cases,
        "clear_strays": _clear_strays_cases,
        "snap_trim_to_rings": _snap_trim_cases,
        "apply_automatic_colour_cleanup": _automatic_cases,
    }
    return {
        f"{function}_{name}": case
        for function, make_cases in cases_by_function.items()
        for name, case in make_cases().items()
    }


def write_colour_cleanup_fixtures(parity_data_dir: Path) -> Path:
    """Write parity_data_dir/colour_cleanup/ (which must not exist yet); returns that folder."""
    folder = parity_data_dir / COLOUR_CLEANUP_FOLDER_NAME
    folder.mkdir(parents=True)
    pack = FixturePackWriter(folder)
    encoder = FixtureEncoder(pack, {})
    with open(os.devnull, "w", encoding="utf-8") as devnull, contextlib.redirect_stdout(devnull):
        recorded = cases()  # apply_automatic_colour_cleanup and snap_trim_to_rings print a line per rule
    for name, case in recorded.items():
        record = {
            "function": case.function,
            "inputs": {key: encoder.encode(value, f"{name}.in.{key}") for key, value in case.inputs.items()},
            "inputs_after": {},
            "output": encoder.encode(case.output, f"{name}.out"),
        }
        encoder.write_stage(name, record)
    pack.finish()
    return folder
