"""OpenCV-dependent colour code on fixed inputs: rgb_to_lab (cv2.cvtColor) and cluster_to_lego (cv2.kmeans).

The golden builds cover these only on the exact library versions they were frozen with. These small tests say sooner,
and with a clearer message, when a new opencv-python changes colour conversion or k-means clustering."""

import support

support.stub_mesh_libraries()
import numpy as np

from image_to_bricks.colours import palette_matching

# Standard sRGB (D65) -> CIE Lab values: (L, a, b)
REFERENCE_LAB = {
    (255, 255, 255): (100.0, 0.0, 0.0),
    (0, 0, 0): (0.0, 0.0, 0.0),
    (255, 0, 0): (53.24, 80.09, 67.20),
    (0, 255, 0): (87.73, -86.18, 83.18),
    (0, 0, 255): (32.30, 79.19, -107.86),
}
LAB_TOLERANCE = 0.6


def test_rgb_to_lab_matches_reference_values() -> None:
    for rgb, expected in REFERENCE_LAB.items():
        actual = palette_matching.rgb_to_lab([rgb])[0]
        assert np.allclose(actual, expected, atol=LAB_TOLERANCE), f"RGB {rgb}: expected Lab {expected}, got {actual}"


def test_cluster_to_lego_separates_three_pure_colours() -> None:
    pure_colours = [(255, 0, 0), (0, 255, 0), (0, 0, 255)]
    voxels_per_colour = 10
    colours = np.repeat(np.array(pure_colours, np.uint8), voxels_per_colour, axis=0).reshape(1, 1, -1, 3)
    mask = np.ones(colours.shape[:-1], bool)
    ids = palette_matching.cluster_to_lego(colours, mask, k=3, max_colours=0).reshape(-1)
    for index, rgb in enumerate(pure_colours):
        block = ids[index * voxels_per_colour : (index + 1) * voxels_per_colour]
        assert len(set(block.tolist())) == 1, f"pure {rgb} voxels were split into several colours: {block.tolist()}"
        expected = palette_matching.nearest_lego_color(rgb)
        assert block[0] == expected, f"pure {rgb}: expected LEGO colour {expected}, got {block[0]}"
    assert len(set(ids.tolist())) == 3, f"expected 3 different LEGO colours, got {sorted(set(ids.tolist()))}"


def test_cluster_to_lego_is_repeatable() -> None:
    rng = np.random.default_rng(7)
    colours = rng.integers(0, 256, size=(1, 1, 200, 3), dtype=np.uint8)
    mask = np.ones(colours.shape[:-1], bool)
    first = palette_matching.cluster_to_lego(colours, mask, k=5, max_colours=0)
    second = palette_matching.cluster_to_lego(colours, mask, k=5, max_colours=0)
    assert np.array_equal(first, second), "k-means gave different colours on two runs with the same input"


if __name__ == "__main__":
    support.run_tests(globals())
