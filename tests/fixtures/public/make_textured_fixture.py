"""Write textured_robot.glb: the robot of figure_shapes.py as a textured mesh (glTF Y-up), our own design.

Why it exists: robot.glb, frog.glb and bear.glb carry vertex colours, so the golden builds never read a texture. This
figure takes its colours from a texture, and it is made to be sensitive: the three corners of every triangle share one
texture coordinate that lies exactly on a corner of four texels. The texel the colour sampling reads there depends on
the last bit of the barycentric sum, so a change in how the sampling adds (np.dot against plain sums, as P4.1a did)
changes the build. The texel to the lower right of each corner has the figure's colour, the other three a contrasting
one.

Only needed when the figure or the texture rule changes; the GLB file is committed. Needs scikit-image (marching
cubes) on top of the project's requirements. Run from the project folder:
    python tests/fixtures/public/make_textured_fixture.py
After regenerating, update the golden files: python tests/test_golden_builds.py textured --update-golden
"""

import os
import sys

import numpy as np
import trimesh
from numpy.typing import NDArray
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from figure_shapes import FIGURE_BUILDERS, figure_distance_and_colour
from make_public_fixtures import mesh_figure

FIGURE_NAME = "robot"
OUTPUT_NAME = "textured_robot.glb"
COARSE_SPACING = 0.05  # figure units between distance samples: twice the vertex-coloured figures' (smaller file)
TEXEL_STEPS = 256  # texture of 257 x 257 texels: a corner at step k has the exact coordinate k / 256
CORNER_SPACING = 32  # texel steps between the corners of two colours
FIRST_CORNER = 16  # texel step of the first corner (row and column)
CORNERS_PER_ROW = TEXEL_STEPS // CORNER_SPACING
CONTRAST_SHIFT = 128  # added to each channel (mod 256) for the texels around a corner


def face_colours(mesh: trimesh.Trimesh) -> NDArray[np.uint8]:
    """uint8 RGB [faces, 3]: the colour of the figure's nearest primitive at each triangle centre."""
    _, colours = figure_distance_and_colour(FIGURE_BUILDERS[FIGURE_NAME](), mesh.triangles_center)
    return colours


def corner_step(colour_index: int) -> tuple[int, int]:
    """(row, column) texel step of the texel corner that holds colour number colour_index."""
    row, column = divmod(colour_index, CORNERS_PER_ROW)
    return FIRST_CORNER + row * CORNER_SPACING, FIRST_CORNER + column * CORNER_SPACING


def contrasting(rgb: NDArray[np.uint8]) -> NDArray[np.uint8]:
    """A colour far from rgb: every channel shifted by half the range."""
    return ((rgb.astype(np.int32) + CONTRAST_SHIFT) % 256).astype(np.uint8)


def texture_and_face_uv(colours: NDArray[np.uint8]) -> tuple[NDArray[np.uint8], NDArray[np.float64]]:
    """(texture [257, 257, 3], uv [faces, 2]): one texel corner per distinct face colour, its coordinate per face.
    colour_at reads texel (int((1 - v) * 256), int(u * 256)): exactly on the corner that is the lower right texel."""
    distinct, colour_of_face = np.unique(colours, axis=0, return_inverse=True)
    if len(distinct) > CORNERS_PER_ROW**2:
        raise ValueError(f"{len(distinct)} colours do not fit the texture")
    texture = np.zeros((TEXEL_STEPS + 1, TEXEL_STEPS + 1, 3), np.uint8)
    corner_uv = np.zeros((len(distinct), 2))
    for colour_index, rgb in enumerate(distinct):
        row, column = corner_step(colour_index)
        texture[row - 1 : row + 1, column - 1 : column + 1] = contrasting(rgb)
        texture[row, column] = rgb
        corner_uv[colour_index] = (column / TEXEL_STEPS, 1.0 - row / TEXEL_STEPS)
    return texture, corner_uv[colour_of_face.ravel()]


def textured_figure() -> trimesh.Trimesh:
    """The coarse figure with unshared vertices, so that each triangle carries its own texture coordinate."""
    figure = mesh_figure(FIGURE_NAME, COARSE_SPACING)
    texture, face_uv = texture_and_face_uv(face_colours(figure))
    vertices = figure.vertices[figure.faces].reshape(-1, 3)
    faces = np.arange(len(vertices)).reshape(-1, 3)
    material = trimesh.visual.material.PBRMaterial(baseColorTexture=Image.fromarray(texture))
    visual = trimesh.visual.TextureVisuals(uv=np.repeat(face_uv, 3, axis=0), material=material)
    return trimesh.Trimesh(vertices=vertices, faces=faces, visual=visual, process=False)


def main() -> None:
    glb_path = os.path.join(HERE, OUTPUT_NAME)
    figure = textured_figure()
    figure.export(glb_path)
    print(f"{glb_path}: {len(figure.faces)} triangles, {os.path.getsize(glb_path) / 1e6:.2f} MB")


if __name__ == "__main__":
    main()
