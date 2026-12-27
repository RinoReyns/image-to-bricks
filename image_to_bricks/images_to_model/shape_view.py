"""--shape-view: which picture the shape model gets, and how its mesh is turned back to the front direction.

The shape model builds a mesh that faces the camera of its input picture (+z, FRONT_DIRECTION). The colour projection
and everything after it assume the character faces +z with the front picture, so a mesh made from, say, the right
picture is turned about the up axis by whole quarter turns until the right picture's camera sees it as the right
picture does (view_geometry.assign_view_directions says where each named camera stands).
"""

from collections.abc import Collection
from typing import Final

import numpy as np
from PIL import Image

from image_to_bricks.images_to_model.mesh import Mesh
from image_to_bricks.images_to_model.projection import FRONT_DIRECTION
from image_to_bricks.images_to_model.type_aliases import FloatArray
from image_to_bricks.images_to_model.view_geometry import (
    DIRECTIONS,
    LEFT_SIDE_SIGN,
    QUARTER_TURNS_PER_TURN,
    assign_view_directions,
)
from image_to_bricks.images_to_model.views import FRONT_VIEW, VIEW_NAMES

DEGREES_PER_QUARTER_TURN: Final = 90
SHAPE_PICTURE_SLOT = FRONT_VIEW  # the shape model's one picture slot is called "front"; it holds the chosen picture
HORIZONTAL_AXES = [0, 2]  # x and z columns of a vertex array (y is up)


def check_shape_view(shape_view: str, given_views: Collection[str]) -> None:
    """Raises ValueError when shape_view is not a view name or its picture was not given (names how to fix it)."""
    if shape_view not in VIEW_NAMES:
        raise ValueError(f"unknown --shape-view {shape_view!r}: choose one of {', '.join(VIEW_NAMES)}")
    if shape_view not in given_views:
        raise ValueError(
            f"--shape-view {shape_view} needs the {shape_view} picture, but only these were given: "
            f"{', '.join(name for name in VIEW_NAMES if name in given_views)} "
            f"(add --{shape_view} FILE or {shape_view}.png in --views)"
        )


def count_quarter_turns_to_front(shape_view: str) -> int:
    """Quarter turns (90 degrees each, about the up axis, +z towards +x) that bring a mesh made from the shape_view
    picture into the pose the colour projection expects: its +z side moves to where shape_view's camera stands."""
    camera_direction = assign_view_directions(DIRECTIONS.index(FRONT_DIRECTION), LEFT_SIDE_SIGN)[shape_view]
    return (DIRECTIONS.index(camera_direction) - DIRECTIONS.index(FRONT_DIRECTION)) % QUARTER_TURNS_PER_TURN


def turn_vertices(vertices: FloatArray, quarter_turns: int) -> FloatArray:
    """Copy of vertices [n, 3] turned about the up (y) axis by quarter_turns * 90 degrees (+z towards +x). Exact:
    only swaps and sign changes, so no rounding."""
    turned = np.array(vertices, dtype=np.float64)
    for _ in range(quarter_turns % QUARTER_TURNS_PER_TURN):
        turned[:, HORIZONTAL_AXES] = np.column_stack([turned[:, 2], -turned[:, 0]])
    return turned


def find_known_front_direction(shape_view: str | None) -> str | None:
    """FRONT_DIRECTION when the mesh came from another picture than the front one and was turned to face it (so the
    painter must not guess it from a front picture that may be a poor view of the shape), else None."""
    if shape_view is None or count_quarter_turns_to_front(shape_view) == 0:
        return None
    return FRONT_DIRECTION


def turn_mesh_to_front(mesh: Mesh, shape_view: str) -> Mesh:
    """The mesh the shape model made from the shape_view picture, turned to face like one made from the front picture
    (the same mesh when shape_view is the front)."""
    quarter_turns = count_quarter_turns_to_front(shape_view)
    return Mesh(turn_vertices(mesh.vertices, quarter_turns), mesh.faces)


def pick_shape_picture(cutouts: dict[str, Image.Image], shape_view: str) -> dict[str, Image.Image]:
    """The one picture handed to the shape model, in its picture slot."""
    return {SHAPE_PICTURE_SLOT: cutouts[shape_view]}


def describe_shape_choice(shape_view: str, given_views: Collection[str]) -> str:
    """The log line that says which picture drives the shape and which ones colour it."""
    degrees = count_quarter_turns_to_front(shape_view) * DEGREES_PER_QUARTER_TURN
    colour_views = ", ".join(name for name in VIEW_NAMES if name in given_views)
    return f"Shape from the {shape_view} picture (turned {degrees} degrees to face front); colour from: {colour_views}"
