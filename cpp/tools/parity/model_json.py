"""The model file of the C++ port (docs/cpp_port/ARCHITECTURE.md, "Model file"): a LegoModel as JSON text.

`itb::model_to_json_text` (cpp/src/core/model_json.cpp) writes the same bytes as `model_to_json_text` here: keys in
alphabetical order, one space of indentation, UTF-8 text, a final newline. The grid is a list of layers of rows of "0"
and "1" characters, [z][y][x], so that the file is readable and needs no binary arrays.
"""

import json
from typing import Any

import numpy as np
from numpy.typing import NDArray

from image_to_bricks.model import LegoModel, PlacedBrick

FORMAT_VERSION = 1
JSON_INDENT_SPACES = 1
FILLED_CELL = "1"
EMPTY_CELL = "0"
GRID_AXIS_COUNT = 3


def model_to_json_text(model: LegoModel) -> str:
    """The text of the model file for `model`."""
    grid = np.asarray(model.grid, dtype=bool)
    document = {
        "accents": [list(accent) for accent in model.accents],
        "base_color": model.base_color,
        "base_layers": model.base_layers,
        "base_margin": model.base_margin,
        "bricks": [_brick_to_json(brick) for brick in model.bricks],
        "format_version": FORMAT_VERSION,
        "front": model.front,
        "grid": [["".join(FILLED_CELL if cell else EMPTY_CELL for cell in row) for row in layer] for layer in grid],
        "grid_shape": list(grid.shape),
    }
    return json.dumps(document, indent=JSON_INDENT_SPACES, sort_keys=True, ensure_ascii=False) + "\n"


def model_from_json_text(text: str) -> LegoModel:
    """The model of a model file; ValueError (with the reason) when the text is not a valid model file."""
    document = json.loads(text)
    if document.get("format_version") != FORMAT_VERSION:
        raise ValueError(f"format_version must be {FORMAT_VERSION}, not {document.get('format_version')!r}")
    return LegoModel(
        grid=_grid_from_json(document["grid"], document["grid_shape"]),
        bricks=[PlacedBrick(**brick) for brick in document["bricks"]],
        base_layers=document["base_layers"],
        base_color=document["base_color"],
        base_margin=document["base_margin"],
        accents=[(z, y, x, label) for z, y, x, label in document["accents"]],
        front=document["front"],
    )


def _brick_to_json(brick: PlacedBrick) -> dict[str, Any]:
    return {
        "x": brick.x,
        "y": brick.y,
        "z": brick.z,
        "w": brick.w,
        "d": brick.d,
        "h_plates": brick.h_plates,
        "color": brick.color,
        "notch": brick.notch,
    }


def _grid_from_json(layers: list[list[str]], shape: list[int]) -> NDArray[np.bool_]:
    """bool [z, y, x] from the rows of "0" and "1"; ValueError when they do not fill `shape`."""
    if len(shape) != GRID_AXIS_COUNT:
        raise ValueError(f"grid_shape must have {GRID_AXIS_COUNT} axes, not {len(shape)}")
    cells = [cell for layer in layers for row in layer for cell in row]
    if len(cells) != int(np.prod(shape)) or set(cells) - {FILLED_CELL, EMPTY_CELL}:
        raise ValueError(f"the grid rows do not fill a grid of shape {shape} with 0 and 1")
    return np.array([cell == FILLED_CELL for cell in cells], dtype=bool).reshape(shape)
