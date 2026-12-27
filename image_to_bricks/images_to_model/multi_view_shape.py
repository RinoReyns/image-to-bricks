"""--shape-views: several pictures drive the shape together (TRELLIS.2 itself takes one picture).

Two ways to hand the pictures to TRELLIS.2 (--shape-views-mode, both used by the ComfyUI-Trellis2 community nodes):
- concat: the image features of all pictures are joined into one longer condition; one model pass per step.
- blend: each sampling step runs the model once per picture and mixes the predictions per voxel, weighted by how much
  the voxel faces that picture's camera (multi_view_blending.py); one pass per picture per step.

The front picture is always one of them, so the mesh faces +z like a mesh made from the front picture alone: nothing is
turned and the colour projection finds the front direction as it always did.
"""

from collections.abc import Collection
from dataclasses import dataclass
from typing import Final

from image_to_bricks.images_to_model.type_aliases import JsonDict
from image_to_bricks.images_to_model.views import FRONT_VIEW, VIEW_NAMES

CONCAT_MODE: Final = "concat"
BLEND_MODE: Final = "blend"
SHAPE_VIEWS_MODES: Final = (CONCAT_MODE, BLEND_MODE)
DEFAULT_SHAPE_VIEWS_MODE: Final = CONCAT_MODE
# softmax sharpness of the blend weights (1/unit of the normalised voxel position); the ComfyUI-Trellis2 default
BLEND_TEMPERATURE: Final = 2.0
MIN_SHAPE_VIEWS: Final = 2  # one picture is the default path or --shape-view
VIEW_LIST_SEPARATOR: Final = ","


@dataclass(frozen=True)
class MultiViewShape:
    """views: the pictures that drive the shape together (front first, in VIEW_NAMES order); mode: CONCAT_MODE or
    BLEND_MODE."""

    views: tuple[str, ...]
    mode: str = DEFAULT_SHAPE_VIEWS_MODE


def parse_shape_views(text: str) -> tuple[str, ...]:
    """Comma-separated view names -> (front, ...) in VIEW_NAMES order. Raises ValueError for an unknown or repeated
    name, fewer than MIN_SHAPE_VIEWS names, or a list without the front picture (names how to fix it)."""
    names = [name.strip() for name in text.split(VIEW_LIST_SEPARATOR)]
    unknown = [name for name in names if name not in VIEW_NAMES]
    if unknown:
        raise ValueError(f"unknown view {unknown[0]!r} in --shape-views: choose from {', '.join(VIEW_NAMES)}")
    if len(set(names)) != len(names):
        raise ValueError(f"--shape-views {text} names a picture twice")
    if len(names) < MIN_SHAPE_VIEWS:
        raise ValueError(f"--shape-views needs at least {MIN_SHAPE_VIEWS} pictures, e.g. front,right")
    if FRONT_VIEW not in names:
        raise ValueError(f"--shape-views must include {FRONT_VIEW} (the mesh faces that picture), e.g. front,right")
    return tuple(name for name in VIEW_NAMES if name in names)


def check_shape_views_given(views: Collection[str], given_views: Collection[str]) -> None:
    """Raises ValueError when a picture of --shape-views was not given (names how to fix it)."""
    missing = [name for name in views if name not in given_views]
    if missing:
        raise ValueError(
            f"--shape-views needs the {missing[0]} picture, but only these were given: "
            f"{', '.join(name for name in VIEW_NAMES if name in given_views)} "
            f"(add --{missing[0]} FILE or {missing[0]}.png in --views)"
        )


def describe_multi_view_shape(multi_view: MultiViewShape, given_views: Collection[str]) -> str:
    """The log line that says which pictures drive the shape, how, and which ones colour it."""
    colour_views = ", ".join(name for name in VIEW_NAMES if name in given_views)
    return (
        f"Shape from the {', '.join(multi_view.views)} pictures together ({multi_view.mode}); "
        f"colour from: {colour_views}"
    )


def describe_multi_view_report(multi_view: MultiViewShape) -> JsonDict:
    """report.json keys of a --shape-views run (added only with the option)."""
    report: JsonDict = {"shape_views_mode": multi_view.mode}
    if multi_view.mode == BLEND_MODE:
        report["shape_blend_temperature"] = BLEND_TEMPERATURE
    return report
