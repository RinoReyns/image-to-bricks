"""A solid body as a voxel grid, seen by the orthographic picture cameras of view_geometry.py: its outline in a
picture (fitted like projection.compute_fit), stretching, carving by a picture's silhouette, and its surface mesh.

Voxel (i, j, k) of `occupied` [x, y, z] has its centre at origin + (i, j, k) * voxel_size; y is up.
"""

from dataclasses import dataclass, replace
from typing import Final

import numpy as np
from scipy import ndimage

from image_to_bricks.images_to_model.clean import (
    DISTANCE_CLAMP,
    SOLID_SMOOTHING,
    SURFACE_SAMPLE_SPACING,
    DistanceGrid,
    extract_surface,
    fill_enclosed_voxels,
    sample_triangle_points,
)
from image_to_bricks.images_to_model.mesh import Mesh
from image_to_bricks.images_to_model.projection import PictureFit, compute_fit
from image_to_bricks.images_to_model.type_aliases import BoolArray, FloatArray

UP_AXIS: Final = 1
OTHER_HORIZONTAL_AXIS: Final = {0: 2, 2: 0}  # x <-> z
# world axis that runs along a picture's screen x, and its sign, per camera direction (view_geometry.project_vertices)
SCREEN_AXIS_BY_DIRECTION: Final = {"+z": (0, 1), "-z": (0, -1), "+x": (2, -1), "-x": (2, 1)}
MESH_MARGIN_VOXELS: Final = 2  # empty border around a voxelised mesh
SURFACE_MARGIN_VOXELS: Final = 4  # empty border before meshing: room for the clamped distance and the smoothing
HALF_VOXEL: Final = 0.5


@dataclass(frozen=True)
class VoxelSolid:
    """occupied [x, y, z] bool; origin: centre of voxel (0, 0, 0); voxel_size: edge length in mesh units."""

    occupied: BoolArray
    origin: FloatArray
    voxel_size: float


def build_block(shape: tuple[int, int, int], voxel_size: float) -> VoxelSolid:
    """A full box of shape [x, y, z] voxels, its first voxel centred at the origin."""
    return VoxelSolid(np.ones(shape, dtype=bool), np.zeros(3), voxel_size)


def voxelise_closed_mesh(mesh: Mesh, cells_high: int) -> VoxelSolid:
    """The voxels inside a closed mesh (and those its surface crosses), cells_high voxels along the height (y)."""
    low, high = mesh.vertices.min(axis=0), mesh.vertices.max(axis=0)
    voxel_size = float(high[UP_AXIS] - low[UP_AXIS]) / cells_high
    corner = low - MESH_MARGIN_VOXELS * voxel_size
    shape = np.ceil((high - low) / voxel_size).astype(int) + 2 * MESH_MARGIN_VOXELS + 1
    points = sample_triangle_points(mesh, SURFACE_SAMPLE_SPACING * voxel_size)
    cells = np.clip(np.floor((points - corner) / voxel_size).astype(int), 0, shape - 1)
    surface = np.zeros(shape, dtype=bool)
    surface[cells[:, 0], cells[:, 1], cells[:, 2]] = True
    occupied = fill_enclosed_voxels(surface, 0)
    return VoxelSolid(occupied, corner + HALF_VOXEL * voxel_size, voxel_size)


def list_voxel_centres(solid: VoxelSolid) -> FloatArray:
    """Centres [n, 3] of the occupied voxels."""
    return np.asarray(solid.origin + np.argwhere(solid.occupied) * solid.voxel_size, dtype=np.float64)


def list_box_corners(solid: VoxelSolid) -> FloatArray:
    """The 8 corners [8, 3] of the box around the occupied voxels (outer faces, not centres)."""
    centres = list_voxel_centres(solid)
    low = centres.min(axis=0) - HALF_VOXEL * solid.voxel_size
    high = centres.max(axis=0) + HALF_VOXEL * solid.voxel_size
    return np.array([[x, y, z] for x in (low[0], high[0]) for y in (low[1], high[1]) for z in (low[2], high[2])])


def fit_solid_to_picture(solid: VoxelSolid, direction: str, mask: BoolArray) -> PictureFit:
    """How the solid seen from direction maps onto the picture with character mask [rows, columns]: its box is
    scaled to the character's height and centred on it, as the colour projection fits a mesh."""
    return compute_fit(list_box_corners(solid), direction, mask)


def draw_solid_outline(solid: VoxelSolid, direction: str, mask: BoolArray) -> BoolArray:
    """Silhouette [rows, columns] of the solid seen from direction, fitted onto the picture of mask."""
    fit = fit_solid_to_picture(solid, direction, mask)
    screen_axis, sign = SCREEN_AXIS_BY_DIRECTION[direction]
    depth_axis = OTHER_HORIZONTAL_AXIS[screen_axis]
    reordered = np.moveaxis(solid.occupied, (screen_axis, UP_AXIS, depth_axis), (0, 1, 2))
    shadow = np.asarray(reordered.any(axis=2), dtype=bool)  # [along screen x, y]
    rows, columns = np.mgrid[0 : mask.shape[0], 0 : mask.shape[1]]
    screen_x = (columns + HALF_VOXEL - fit.image_x) / fit.scale + fit.mesh_x
    screen_y = fit.mesh_y - (rows + HALF_VOXEL - fit.image_y) / fit.scale
    along = np.rint((sign * screen_x - solid.origin[screen_axis]) / solid.voxel_size).astype(int)
    up = np.rint((screen_y - solid.origin[UP_AXIS]) / solid.voxel_size).astype(int)
    inside = (along >= 0) & (along < shadow.shape[0]) & (up >= 0) & (up < shadow.shape[1])
    outline = np.zeros(mask.shape, dtype=bool)
    outline[inside] = shadow[along[inside], up[inside]]
    return outline


def measure_aspect(mask: BoolArray) -> float:
    """Width / height of the box around the mask's pixels."""
    rows, columns = np.nonzero(mask)
    return float(np.ptp(columns) + 1) / float(np.ptp(rows) + 1)


def measure_outline_aspect(solid: VoxelSolid, direction: str) -> float:
    """Width / height of the solid's box seen from direction."""
    screen_axis, _ = SCREEN_AXIS_BY_DIRECTION[direction]
    extent = np.ptp(list_box_corners(solid), axis=0)
    return float(extent[screen_axis] / extent[UP_AXIS])


def stretch_solid(solid: VoxelSolid, axis: int, factor: float) -> VoxelSolid:
    """The solid resampled (nearest voxel) to factor times its length along a horizontal axis, about its centre."""
    zoom = np.ones(3)
    zoom[axis] = factor
    occupied = ndimage.zoom(solid.occupied.astype(np.uint8), zoom, order=0, grid_mode=True, mode="nearest") > 0
    old_centre = solid.origin[axis] + (solid.occupied.shape[axis] - 1) * solid.voxel_size / 2
    origin = solid.origin.copy()
    origin[axis] = old_centre - (occupied.shape[axis] - 1) * solid.voxel_size / 2
    return replace(solid, occupied=occupied, origin=origin)


def keep_largest_piece(occupied: BoolArray) -> BoolArray:
    """Only the largest face-connected piece of the voxels."""
    labels, piece_count = ndimage.label(occupied)
    if piece_count <= 1:
        return occupied
    sizes = np.bincount(labels.ravel())[1:]
    return np.asarray(labels == 1 + int(np.argmax(sizes)), dtype=bool)


def carve_solid(solid: VoxelSolid, direction: str, mask: BoolArray, tolerance_pixels: int) -> VoxelSolid:
    """The solid without the voxels whose centre falls outside the character mask (grown by tolerance_pixels) seen
    from direction; only the largest piece is kept."""
    fit = fit_solid_to_picture(solid, direction, mask)
    grown = ndimage.binary_dilation(mask, iterations=tolerance_pixels) if tolerance_pixels > 0 else mask
    indices = np.argwhere(solid.occupied)
    screen_axis, sign = SCREEN_AXIS_BY_DIRECTION[direction]
    centres = solid.origin + indices * solid.voxel_size
    columns = np.floor((sign * centres[:, screen_axis] - fit.mesh_x) * fit.scale + fit.image_x).astype(int)
    rows = np.floor(fit.image_y - (centres[:, UP_AXIS] - fit.mesh_y) * fit.scale).astype(int)
    on_picture = (rows >= 0) & (rows < mask.shape[0]) & (columns >= 0) & (columns < mask.shape[1])
    kept = np.zeros(len(indices), dtype=bool)
    kept[on_picture] = grown[rows[on_picture], columns[on_picture]]
    occupied = np.zeros_like(solid.occupied)
    occupied[tuple(indices[kept].T)] = True
    return replace(solid, occupied=keep_largest_piece(occupied))


def compute_signed_field(occupied: BoolArray) -> FloatArray:
    """Signed distance (voxel units, negative inside, clamped to +-DISTANCE_CLAMP) whose zero level lies half a
    voxel outside the occupied voxel centres."""
    inside = ndimage.distance_transform_edt(occupied) - HALF_VOXEL
    outside = ndimage.distance_transform_edt(~occupied) - HALF_VOXEL
    field = np.where(occupied, -inside, outside)
    return np.asarray(np.clip(field, -DISTANCE_CLAMP, DISTANCE_CLAMP), dtype=np.float64)


def mesh_solid(solid: VoxelSolid) -> Mesh:
    """The solid's surface: one closed mesh (lightly smoothed, marching cubes; needs scikit-image)."""
    padded = np.pad(solid.occupied, SURFACE_MARGIN_VOXELS)
    corner = solid.origin - (SURFACE_MARGIN_VOXELS + HALF_VOXEL) * solid.voxel_size
    return extract_surface(DistanceGrid(compute_signed_field(padded), corner, solid.voxel_size), SOLID_SMOOTHING)


def count_voxels(solid: VoxelSolid) -> int:
    """Number of occupied voxels."""
    return int(np.count_nonzero(solid.occupied))
