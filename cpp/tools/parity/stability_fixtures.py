"""Parity fixtures of the C++ stability check (`itb::analysis`, P6.4): image_to_bricks/analysis/stability.py
`stability_check` (centre of mass, support hull, tip angle and the side of the nearest edge) and the connection rows
of `report` (parts that would fall off, weak joints, single-stud footings).

A golden case names the final model of a golden build (`golden`: the model file build_model.model.json next to its
pack) instead of copying it; a synthetic case stores a small model (`grid` as uint8, `pieces` as rows x, y, z, width,
depth, height, colour, notch, `base_layers`) for what the golden builds do not reach: parts that fall off, weak
joints and footings, a centre of mass outside the support area or on its edge, equally near edges, an empty bottom
layer. `min_tip_angle` is stored when it is not the default. The output: `check` (com_mm and figure_com_mm as
[x, y, z] or null, min_tip_angle; when Python's "ok" is not None also dist_mm, height_mm, direction, tip_angle,
extra_margin_studs, ok), `counts` (components, disconnected pieces, weak joints, single-stud footings) and `rows`
(kind, piece index, studs, pieces affected; Python's `_row` is caught before it writes the piece out). The centre of
mass and the distances are sums and products, the same on every platform, and are stored exactly; the tip angle and
the extra margin go through the platform's atan2 and tan and are stored to 12 significant digits, so that the
fixtures are the same on every platform. make_stage_fixtures.py writes them, so `--check` finds stale ones."""

from collections.abc import Iterable, Mapping, Sequence
from pathlib import Path
from typing import Any
from unittest import mock

import numpy as np
from parity.l_accent_scenes import piece_rows_with_notch
from parity.parallel_jobs import Job, run_jobs
from parity.placement_fixtures import FixtureRecord, write_records
from parity.stage_model import load_final_model

from image_to_bricks.analysis import stability
from image_to_bricks.model import LegoModel, PlacedBrick, owner_grid

STABILITY_FOLDER_NAME = "stability"
STABILITY_FUNCTION = "image_to_bricks.analysis.stability.stability_check and the rows of report"
GOLDEN_MODELS = ("robot", "frog", "bear")
LIBM_DIGITS = "{:.12g}"  # how the values that go through atan2 and tan are stored
GREY, RED, BLUE = 8, 5, 7

type Pieces = list[PlacedBrick]


class JsonObject(tuple[tuple[str, object], ...]):
    """Members by name, written as a JSON object (stage_encoding.py writes a tuple with `_asdict` by its fields, where
    a dict would become {"pairs": ...})."""

    def __new__(cls, values: Mapping[str, object] | Iterable[tuple[str, object]]) -> "JsonObject":
        """The object of a mapping or of (name, value) pairs (what pickle hands back), in their order."""
        return super().__new__(cls, tuple(dict(values).items()))

    def _asdict(self) -> dict[str, object]:
        return dict(self)


def _plate(x: int, y: int, z: int, size: tuple[int, int] = (1, 1), colour: int = RED) -> PlacedBrick:
    """A plate of width x depth studs."""
    return PlacedBrick(x, y, z, size[0], size[1], 1, colour)


def _scene(name: str) -> tuple[Pieces, tuple[int, int, int], int, float | None]:
    """The pieces, the grid's shape, the stand's layers and the minimum tip angle (None: the default) of a case."""
    if name == "parts_and_joints":  # footings, weak joints, an L piece and two parts that fall off
        pieces = [
            _plate(0, 0, 0, (6, 4), GREY),
            _plate(0, 0, 1, (2, 2)),
            _plate(4, 0, 1),
            _plate(4, 2, 1, colour=BLUE),
            PlacedBrick(0, 2, 1, 2, 2, 1, RED, 3),
            _plate(1, 1, 2),
            _plate(4, 0, 2),
            _plate(2, 3, 3),
            _plate(5, 3, 3, colour=BLUE),
        ]
        return pieces, (4, 4, 6), 1, None
    if name == "tips_over":  # no stand; the centre of mass lies beyond the only cell of the bottom layer
        return [_plate(0, 0, 0), _plate(0, 0, 1, (4, 1)), _plate(0, 0, 2, (4, 1))], (3, 1, 4), 0, 20.0
    if name == "centre_on_edge":  # the centre of mass lies on the diagonal edge of the support area
        return [_plate(0, 0, 0), _plate(1, 1, 1)], (2, 2, 2), 0, 20.0
    if name == "equal_edges":  # a column in the middle of a square stand: four edges equally near
        column = [_plate(1, 1, z) for z in range(1, 4)]
        return [_plate(0, 0, 0, (3, 3), GREY), *column], (4, 3, 3), 1, None
    if name == "empty_bottom":  # nothing in the lowest layer: no support area
        return [_plate(0, 0, 1, (2, 1))], (2, 1, 2), 0, None
    raise ValueError(f"unknown stability scene {name}")


SCENES = ("parts_and_joints", "tips_over", "centre_on_edge", "equal_edges", "empty_bottom")


def _point(value: Sequence[float] | None) -> list[float] | None:
    return None if value is None else [float(coordinate) for coordinate in value]


def _check_output(check: dict[str, Any]) -> JsonObject:
    """Python's dict as the case stores it (see the module's notes)."""
    stored: dict[str, object] = {
        "com_mm": _point(check["com_mm"]),
        "figure_com_mm": _point(check["figure_com_mm"]),
        "min_tip_angle": float(check["min_tip_angle"]),
    }
    if check["ok"] is None:
        return JsonObject(stored | {"ok": None})
    return JsonObject(
        stored
        | {
            "dist_mm": float(check["dist_mm"]),
            "height_mm": float(check["height_mm"]),
            "direction": check["direction"],
            "tip_angle": float(LIBM_DIGITS.format(check["tip_angle"])),
            "extra_margin_studs": float(LIBM_DIGITS.format(check["extra_margin_studs"])),
            "ok": bool(check["ok"]),
        }
    )


def _report_output(model: LegoModel, min_tip_angle: float | None) -> JsonObject:
    """What `report` returns for the model, its rows as (kind, piece index, studs, pieces affected)."""

    def row(_: LegoModel, kind: str, index: int, studs: int, pieces_affected: int) -> list[object]:
        return [kind, index, studs, pieces_affected]

    with mock.patch.object(stability, "_row", row):
        result = stability.report(model, min_tip_angle=min_tip_angle, verbose=False)
    counts = [result[key] for key in ("components", "disconnected_pieces", "weak_joints", "single_stud_footings")]
    return JsonObject({"check": _check_output(result["stability"]), "counts": counts, "rows": result["rows"]})


def _golden_case(name: str, parity_data_dir: Path) -> tuple[str, FixtureRecord]:
    """The case of a golden build's final model."""
    model = load_final_model(parity_data_dir / name)
    return name, FixtureRecord(STABILITY_FUNCTION, {"golden": name}, {}, _report_output(model, None))


def _scene_case(name: str) -> tuple[str, FixtureRecord]:
    """The case of a synthetic model."""
    pieces, shape, base_layers, min_tip_angle = _scene(name)
    grid = owner_grid(pieces, shape) >= 0
    model = LegoModel(grid=grid, bricks=pieces, base_layers=base_layers)
    inputs: dict[str, object] = {
        "grid": grid.astype(np.uint8),
        "pieces": piece_rows_with_notch(pieces),
        "base_layers": base_layers,
    }
    if min_tip_angle is not None:
        inputs["min_tip_angle"] = min_tip_angle
    return name, FixtureRecord(STABILITY_FUNCTION, inputs, {}, _report_output(model, min_tip_angle))


def cases(parity_data_dir: Path) -> dict[str, FixtureRecord]:
    """Every case by name, built in parallel (parallel_jobs.py); the golden packs must be in parity_data_dir."""
    jobs: list[Job[tuple[str, FixtureRecord]]] = [(_golden_case, (name, parity_data_dir)) for name in GOLDEN_MODELS]
    jobs += [(_scene_case, (name,)) for name in SCENES]
    return dict(run_jobs(jobs))


def write_stability_fixtures(parity_data_dir: Path) -> Path:
    """Write parity_data_dir/stability/ (which must not exist yet) from the golden packs in it; returns that folder."""
    return write_records(parity_data_dir / STABILITY_FOLDER_NAME, cases(parity_data_dir))
