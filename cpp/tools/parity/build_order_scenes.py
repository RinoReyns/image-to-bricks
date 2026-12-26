"""The hand-built scenes of the build_order pack (build_order_fixtures.py): small models for what the golden builds
and the option sets do not reach, each with the stock that its owned layers are computed with.

Every scene is a few plates in one row (y = 0), so that the layers can be read off the code:
- one_hanging_plate: a plate in the air at column 3 that a wide plate clamps from above (one sub-assembly);
- nested_parts: a tall hanging part with a second hanging plate inside it (a sub-assembly of a sub-assembly, S1.1);
- shared_clamp: two hanging plates under one wide plate (one unit of two groups);
- same_layer_units: two hanging plates with a clamp each on the same layer (colour indexes 0 and 1);
- floating_plate: a plate in the air with a piece over its studs two layers up and no piece on it (floating, clamped);
- blocked_unit: a part whose join layer lies above a built piece that overhangs it (blocked from above);
- neighbouring_units: two parts clamped on the same layer, the second overhanging the first (the pieces of a unit that
  joins on the same layer are not "built before", so the first is not blocked);
- three_parts_two_clamps: two clamps and three hanging plates, the third under both (three groups, two joining pieces,
  one unit: the groups merge into the first unit, which fixes the order of its joining pieces);
- l_pieces_stock: plates, a brick, a rotated rectangle and L pieces against a stock that owns some of them."""

from typing import NamedTuple

from image_to_bricks.model import PlacedBrick

GREY, RED = 8, 5


class SceneStock(NamedTuple):
    """The owned pieces of a scene: rectangles as (height, width, depth, colour, quantity), L pieces as (height,
    colour, quantity)."""

    have: tuple[tuple[int, int, int, int, int], ...]
    l_have: tuple[tuple[int, int, int], ...]


class Scene(NamedTuple):
    """The pieces of a scene and its stock."""

    pieces: list[PlacedBrick]
    stock: SceneStock


def _plate(x: int, z: int, width: int = 1, colour: int = GREY) -> PlacedBrick:
    """A plate `width` studs wide in row 0 on layer z."""
    return PlacedBrick(x, 0, z, width, 1, 1, colour)


def _foot_and_column(x: int, layers: int) -> list[PlacedBrick]:
    """Plates of one stud one on the other at column x, from layer 0 up to layers - 1."""
    return [_plate(x, z, colour=RED if z % 2 else GREY) for z in range(layers)]


_PLATE_STOCK = SceneStock(have=((1, 1, 1, GREY, 3), (1, 4, 1, GREY, 1), (1, 2, 1, GREY, 1)), l_have=())


def _one_hanging_plate() -> Scene:
    pieces = [_plate(0, 0, 2), _plate(0, 1, colour=RED), _plate(3, 1), _plate(0, 2, 4)]
    return Scene(pieces, _PLATE_STOCK)


def _nested_parts() -> Scene:
    column = _foot_and_column(0, 4)
    pieces = [*column, _plate(0, 4, 7), _plate(3, 1), _plate(3, 2), _plate(3, 3), _plate(6, 3, colour=RED)]
    return Scene(pieces, _PLATE_STOCK)


def _shared_clamp() -> Scene:
    pieces = [*_foot_and_column(0, 2), _plate(3, 1), _plate(5, 1, colour=RED), _plate(0, 2, 6)]
    return Scene(pieces, _PLATE_STOCK)


def _same_layer_units() -> Scene:
    pieces = [*_foot_and_column(0, 2), _plate(3, 1), _plate(0, 2, 4), *_foot_and_column(8, 2), _plate(9, 1)]
    pieces += [_plate(8, 2, 2)]
    return Scene(pieces, _PLATE_STOCK)


def _floating_plate() -> Scene:
    pieces = [*_foot_and_column(0, 3), _plate(3, 1, colour=RED), _plate(0, 3, 4)]
    return Scene(pieces, _PLATE_STOCK)


def _blocked_unit() -> Scene:
    pieces = [*_foot_and_column(7, 3), PlacedBrick(3, 0, 1, 2, 1, 1, GREY), _plate(3, 2), _plate(3, 3)]
    pieces += [_plate(4, 3, 4, RED), _plate(3, 4, 5)]
    return Scene(pieces, _PLATE_STOCK)


def _neighbouring_units() -> Scene:
    pieces = [*_foot_and_column(0, 4), *[_plate(7, z) for z in range(4)]]
    pieces += [PlacedBrick(3, 0, 1, 2, 1, 1, GREY), _plate(3, 2), _plate(3, 3), _plate(4, 3, colour=RED)]
    pieces += [_plate(0, 4, 4), _plate(4, 4, 4, RED)]
    return Scene(pieces, _PLATE_STOCK)


def _three_parts_two_clamps() -> Scene:
    columns = [_plate(x, z) for x in (0, 7) for z in (0, 1)]
    hanging = [_plate(1, 1), _plate(6, 1), PlacedBrick(3, 1, 1, 2, 1, 1, RED)]
    clamps = [PlacedBrick(0, 0, 2, 4, 2, 1, GREY), PlacedBrick(4, 0, 2, 4, 2, 1, GREY)]
    return Scene([*columns, *hanging, *clamps], _PLATE_STOCK)


def _l_pieces_stock() -> Scene:
    pieces = [
        PlacedBrick(0, 0, 0, 4, 2, 1, GREY),
        PlacedBrick(4, 0, 0, 2, 4, 1, GREY),
        PlacedBrick(0, 2, 0, 2, 2, 1, RED, 0),
        PlacedBrick(2, 2, 0, 2, 2, 1, RED, 3),
        PlacedBrick(0, 0, 1, 2, 2, 3, RED, 1),
        PlacedBrick(2, 0, 1, 2, 2, 3, RED),
        PlacedBrick(4, 0, 1, 2, 2, 1, GREY, 2),
        PlacedBrick(0, 2, 1, 1, 1, 1, GREY),
    ]
    stock = SceneStock(have=((1, 4, 2, GREY, 2), (3, 2, 2, RED, 1)), l_have=((1, RED, 1), (3, RED, 1)))
    return Scene(pieces, stock)


SCENES = {
    "one_hanging_plate": _one_hanging_plate,
    "nested_parts": _nested_parts,
    "shared_clamp": _shared_clamp,
    "same_layer_units": _same_layer_units,
    "floating_plate": _floating_plate,
    "blocked_unit": _blocked_unit,
    "neighbouring_units": _neighbouring_units,
    "three_parts_two_clamps": _three_parts_two_clamps,
    "l_pieces_stock": _l_pieces_stock,
}
