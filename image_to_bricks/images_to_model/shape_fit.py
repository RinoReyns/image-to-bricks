"""--shape-fit: one solid body that matches the outline of every given picture (QUALITY_PLAN.md 4a).

The cleaned shape-model mesh is turned so that the front picture's camera stands at +z (FRONT_DIRECTION), then:
- closed mesh: filled with voxels, stretched along z to each side picture's length / height, and carved by every
  picture's silhouette. A picture whose outline still matches below min_iou after stretching is skipped with a WARNING:
  it shows another pose (or a poor cut-out) and would cut the body apart. Nothing used: the mesh is kept as it is.
- open mesh (a torn shell encloses nothing): the visual hull, a block carved by every silhouette, then rounded by the
  mesh's outline seen from above when that keeps every picture's match. Needs a left or right picture for the depth.
The pictures must show the same pose. The pipeline cleans the fitted solid like a shape-model mesh.
"""

from collections.abc import Collection
from dataclasses import dataclass
from typing import Final

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage

from image_to_bricks.images_to_model.mesh import Mesh
from image_to_bricks.images_to_model.projection import FRONT_DIRECTION, choose_front_direction
from image_to_bricks.images_to_model.shape_view import turn_vertices
from image_to_bricks.images_to_model.type_aliases import BoolArray, JsonDict
from image_to_bricks.images_to_model.view_geometry import (
    DIRECTIONS,
    LEFT_SIDE_SIGN,
    QUARTER_TURNS_PER_TURN,
    assign_view_directions,
    compute_mask_iou,
)
from image_to_bricks.images_to_model.views import FRONT_VIEW, VIEW_NAMES
from image_to_bricks.images_to_model.voxel_solid import (
    UP_AXIS,
    VoxelSolid,
    build_block,
    carve_solid,
    draw_solid_outline,
    keep_largest_piece,
    measure_aspect,
    measure_outline_aspect,
    mesh_solid,
    stretch_solid,
    voxelise_closed_mesh,
)

DEFAULT_SHAPE_FIT_MIN_IOU: Final = 0.75  # outline match (IoU 0-1) a picture needs after stretching to carve
SHAPE_FIT_CELLS_HIGH: Final = 128  # voxels along the height of the solid
CARVE_TOLERANCE_PIXELS: Final = 3  # silhouettes are grown by this before carving (cut-out edge, voxel steps)
TOP_OUTLINE_MARGIN_VOXELS: Final = 2  # the mesh's outline from above is grown by this before it rounds the hull
DEPTH_AXIS: Final = 2  # z: front to back of a character facing +z
SIDE_VIEWS: Final = ("left", "right")  # pictures that show the depth (z) of a character facing +z
IOU_DIGITS: Final = 4
STRETCH_DIGITS: Final = 3
VOXEL_SIZE_DIGITS: Final = 6
SOURCE_SHAPE_MODEL: Final = "shape_model_mesh"
SOURCE_VISUAL_HULL: Final = "visual_hull"
SOURCE_UNCHANGED: Final = "unchanged"


@dataclass(frozen=True)
class ShapeFitSettings:
    """min_iou: outline match a picture needs (after stretching) to carve the solid; cells_high: voxels along the
    height; tolerance_pixels: growth of every silhouette before carving."""

    min_iou: float = DEFAULT_SHAPE_FIT_MIN_IOU
    cells_high: int = SHAPE_FIT_CELLS_HIGH
    tolerance_pixels: int = CARVE_TOLERANCE_PIXELS


@dataclass(frozen=True)
class FitPictures:
    """Character mask [rows, columns] and camera direction (in the +z front frame) of every given picture."""

    masks: dict[str, BoolArray]
    cameras: dict[str, str]


@dataclass
class ShapeFitResult:
    """The fitted mesh (+z front frame), whether it differs from the shape-model mesh, the report entry and the log
    lines (WARNING lines included)."""

    mesh: Mesh
    changed: bool
    report: JsonDict
    messages: list[str]


def check_shape_fit_views(given_views: Collection[str]) -> None:
    """Raises ValueError when only the front picture was given (nothing to fit the shape to)."""
    if not any(name != FRONT_VIEW for name in given_views):
        raise ValueError("--shape-fit needs a left, back or right picture besides the front one")


def describe_shape_fit(given_views: Collection[str]) -> str:
    """The log line of --shape-fit."""
    names = ", ".join(name for name in VIEW_NAMES if name in given_views)
    return f"Shape fit: one solid that matches the outlines of the {names} pictures"


def turn_to_front_camera(mesh: Mesh, front_direction: str) -> Mesh:
    """The mesh turned about the up axis so that the camera at front_direction stands at FRONT_DIRECTION."""
    quarter_turns = (DIRECTIONS.index(FRONT_DIRECTION) - DIRECTIONS.index(front_direction)) % QUARTER_TURNS_PER_TURN
    return Mesh(turn_vertices(mesh.vertices, quarter_turns), mesh.faces)


def build_fit_pictures(masks: dict[str, BoolArray]) -> FitPictures:
    """The masks with their cameras in the +z front frame (view_geometry.assign_view_directions)."""
    cameras = assign_view_directions(DIRECTIONS.index(FRONT_DIRECTION), LEFT_SIDE_SIGN)
    ordered = {name: masks[name] for name in VIEW_NAMES if name in masks}
    return FitPictures(ordered, {name: cameras[name] for name in ordered})


def measure_match(solid: VoxelSolid, pictures: FitPictures, name: str) -> float:
    """Outline match (IoU 0-1) of the solid with the named picture."""
    mask = pictures.masks[name]
    return compute_mask_iou(draw_solid_outline(solid, pictures.cameras[name], mask), mask)


def measure_all_matches(solid: VoxelSolid, pictures: FitPictures) -> dict[str, float]:
    """Outline match of the solid with every picture, rounded for the report."""
    return {name: round(measure_match(solid, pictures, name), IOU_DIGITS) for name in pictures.masks}


def stretch_to_side_picture(solid: VoxelSolid, pictures: FitPictures, name: str) -> tuple[VoxelSolid, float | None]:
    """For a side picture: the solid stretched along z to the picture's length / height, and the factor. Other
    pictures: the solid unchanged and None."""
    if name not in SIDE_VIEWS:
        return solid, None
    camera = pictures.cameras[name]
    factor = measure_aspect(pictures.masks[name]) / measure_outline_aspect(solid, camera)
    return stretch_solid(solid, DEPTH_AXIS, factor), factor


def fit_to_picture(
    solid: VoxelSolid, pictures: FitPictures, name: str, settings: ShapeFitSettings
) -> tuple[VoxelSolid, JsonDict, str | None]:
    """Stretch (side pictures) and carve the solid by one picture, unless its match after stretching stays below
    settings.min_iou. Returns (solid, the picture's report entry, WARNING line or None)."""
    iou_before = measure_match(solid, pictures, name)
    entry: JsonDict = {"camera": pictures.cameras[name], "iou_before": round(iou_before, IOU_DIGITS)}
    stretched, factor = stretch_to_side_picture(solid, pictures, name)
    match = measure_match(stretched, pictures, name)
    if factor is not None:
        entry["stretch"] = round(factor, STRETCH_DIGITS)
    entry["iou_after_stretch"] = round(match, IOU_DIGITS)
    entry["used"] = match >= settings.min_iou
    if not entry["used"]:
        stretched_note = " after stretching" if factor is not None else ""
        warning = (
            f"WARNING: shape fit skips the {name} picture: its outline matches {match:.2f} < {settings.min_iou:.2f}"
            f"{stretched_note} (does it show the same pose?)"
        )
        return solid, entry, warning
    carved = carve_solid(stretched, pictures.cameras[name], pictures.masks[name], settings.tolerance_pixels)
    return carved, entry, None


def fit_closed_mesh(
    mesh: Mesh, pictures: FitPictures, settings: ShapeFitSettings
) -> tuple[VoxelSolid, dict[str, JsonDict], list[str]]:
    """The closed mesh filled with voxels, then stretched and carved picture by picture. Returns (solid, report
    entry per picture, WARNING lines)."""
    solid = voxelise_closed_mesh(mesh, settings.cells_high)
    entries, warnings = {}, []
    for name in pictures.masks:
        solid, entries[name], warning = fit_to_picture(solid, pictures, name, settings)
        if warning is not None:
            warnings.append(warning)
    return solid, entries, warnings


def build_visual_hull(pictures: FitPictures, voxel_size: float, settings: ShapeFitSettings) -> VoxelSolid | None:
    """A block as wide as the front picture and as long as the first side picture (relative to the height), carved
    by every picture. None without a side picture (nothing gives the depth)."""
    side = next((name for name in SIDE_VIEWS if name in pictures.masks), None)
    if side is None:
        return None
    cells_high = settings.cells_high
    width = max(1, round(cells_high * measure_aspect(pictures.masks[FRONT_VIEW])))
    depth = max(1, round(cells_high * measure_aspect(pictures.masks[side])))
    hull = build_block((width, cells_high, depth), voxel_size)
    for name, mask in pictures.masks.items():
        hull = carve_solid(hull, pictures.cameras[name], mask, settings.tolerance_pixels)
    return hull


def draw_top_outline(mesh: Mesh, solid: VoxelSolid) -> BoolArray:
    """The mesh seen from above (x, z), filled and grown by TOP_OUTLINE_MARGIN_VOXELS, stretched over the box of
    the solid's voxels; [x, z] like the solid's grid."""
    width, _, depth = solid.occupied.shape
    occupied_columns = np.argwhere(solid.occupied.any(axis=UP_AXIS))
    low_cell, high_cell = occupied_columns.min(axis=0), occupied_columns.max(axis=0) + 1
    horizontal = mesh.vertices[:, [0, DEPTH_AXIS]]
    low, span = horizontal.min(axis=0), np.maximum(np.ptp(horizontal, axis=0), np.finfo(float).tiny)
    cells = low_cell + (horizontal - low) / span * (high_cell - low_cell)
    canvas = Image.new("1", (depth, width), 0)  # columns z, rows x
    draw = ImageDraw.Draw(canvas)
    for face in mesh.faces:
        draw.polygon([(cells[i, 1], cells[i, 0]) for i in face], fill=1)
    outline = ndimage.binary_fill_holes(np.asarray(canvas, dtype=bool))
    return np.asarray(ndimage.binary_dilation(outline, iterations=TOP_OUTLINE_MARGIN_VOXELS), dtype=bool)


def round_from_above(
    hull: VoxelSolid, mesh: Mesh, pictures: FitPictures, settings: ShapeFitSettings
) -> tuple[VoxelSolid, bool]:
    """The hull cut by the mesh's outline seen from above, when every picture still matches at least
    settings.min_iou. Returns (solid, rounded)."""
    plan = draw_top_outline(mesh, hull)
    rounded = VoxelSolid(keep_largest_piece(hull.occupied & plan[:, None, :]), hull.origin, hull.voxel_size)
    if min(measure_all_matches(rounded, pictures).values()) < settings.min_iou:
        return hull, False
    return rounded, True


def fit_open_mesh(mesh: Mesh, pictures: FitPictures, settings: ShapeFitSettings) -> tuple[VoxelSolid | None, JsonDict]:
    """The visual hull rounded from above, sized in the mesh's units. Returns (solid or None without a side
    picture, report entries)."""
    voxel_size = float(np.ptp(mesh.vertices[:, UP_AXIS])) / settings.cells_high
    hull = build_visual_hull(pictures, voxel_size, settings)
    if hull is None:
        return None, {}
    solid, rounded = round_from_above(hull, mesh, pictures, settings)
    return solid, {"rounded_from_above": rounded}


def describe_source(source: str, final_matches: dict[str, float]) -> str:
    """The log line that says where the fitted shape comes from and how well it matches each picture."""
    origin = {
        SOURCE_SHAPE_MODEL: "the shape model's closed mesh, stretched and carved by the pictures",
        SOURCE_VISUAL_HULL: "the pictures' outlines (visual hull; the shape model's mesh is open)",
        SOURCE_UNCHANGED: "the shape model's mesh, unchanged",
    }[source]
    if not final_matches:
        return f"Shape fit: {origin}"
    matches = ", ".join(f"{name} {value:.2f}" for name, value in final_matches.items())
    return f"Shape fit: {origin}; outline match {matches}"


def choose_fitted_solid(
    mesh: Mesh, pictures: FitPictures, settings: ShapeFitSettings, report: JsonDict, *, is_closed: bool
) -> tuple[VoxelSolid | None, list[str]]:
    """The fitted solid (None: keep the mesh as it is) and the WARNING lines; the per-picture entries (closed mesh)
    or the rounding (open mesh) go into report."""
    if is_closed:
        solid, report["pictures"], warnings = fit_closed_mesh(mesh, pictures, settings)
        is_used = any(entry["used"] for entry in report["pictures"].values())
        return (solid if is_used else None), warnings
    hull, hull_entries = fit_open_mesh(mesh, pictures, settings)
    report.update(hull_entries)
    if hull is None:
        return None, ["WARNING: shape fit needs a left or right picture for an open mesh; the mesh is kept as it is"]
    return hull, []


def fit_shape(mesh: Mesh, pictures: FitPictures, settings: ShapeFitSettings, *, is_closed: bool) -> ShapeFitResult:
    """The fitted solid of a mesh already turned to the +z front frame (see run_shape_fit)."""
    report: JsonDict = {"min_iou": settings.min_iou, "closed_mesh": is_closed}
    solid, warnings = choose_fitted_solid(mesh, pictures, settings, report, is_closed=is_closed)
    if solid is None:
        report.update({"source": SOURCE_UNCHANGED, "iou": {}})
        messages = [describe_source(SOURCE_UNCHANGED, {}), *warnings]
        return ShapeFitResult(mesh=mesh, changed=False, report=report, messages=messages)
    report["source"] = SOURCE_SHAPE_MODEL if is_closed else SOURCE_VISUAL_HULL
    report["voxel_size"] = round(solid.voxel_size, VOXEL_SIZE_DIGITS)
    report["iou"] = measure_all_matches(solid, pictures)
    messages = [describe_source(report["source"], report["iou"]), *warnings]
    return ShapeFitResult(mesh=mesh_solid(solid), changed=True, report=report, messages=messages)


def run_shape_fit(
    mesh: Mesh,
    masks: dict[str, BoolArray],
    known_front_direction: str | None,
    settings: ShapeFitSettings,
    *,
    is_closed: bool,
) -> ShapeFitResult:
    """Fit the cleaned shape-model mesh to the character masks [rows, columns] by view name (front required).
    The front camera is known_front_direction, or found from the front outline as the colour projection does; the
    result faces FRONT_DIRECTION. is_closed: the mesh is one watertight piece (else it is treated as a torn shell)."""
    front_direction = known_front_direction or choose_front_direction(mesh, masks[FRONT_VIEW])
    turned = turn_to_front_camera(mesh, front_direction)
    result = fit_shape(turned, build_fit_pictures(masks), settings, is_closed=is_closed)
    result.report = {"front_direction": front_direction, **result.report}
    return result
