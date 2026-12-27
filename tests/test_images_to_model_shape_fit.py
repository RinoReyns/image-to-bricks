"""--shape-fit: the solid follows every picture's outline (voxel outline, stretch, carve, visual hull), a picture of
another pose is skipped with a WARNING, the pipeline paints the fitted mesh facing +z and reports the fit, bad options
are rejected before any model loads, and without the option the output is exactly the old one."""

import contextlib
import hashlib
import io
import json
from pathlib import Path

import numpy as np
import support
from images_to_model_fakes import FakePainter, build_fake_engines
from images_to_model_helpers import assert_raises, build_icosphere, require_scikit_image
from test_images_to_model_pipeline import save_view, write_views
from test_images_to_model_shape_view import (
    DEFAULT_PATH_HASHES,
    DEFAULT_PATH_KEYS,
    DEFAULT_PATH_REPORT_HASH,
    RecordingPainter,
    hash_file,
    normalise_report_text,
    run_with_fakes,
    write_four_views,
)

from image_to_bricks.images_to_model.clean import check_watertight, count_pieces
from image_to_bricks.images_to_model.cli import build_argument_parser, run_cli
from image_to_bricks.images_to_model.engines import Engines
from image_to_bricks.images_to_model.mesh import Mesh
from image_to_bricks.images_to_model.pipeline import ModelSettings
from image_to_bricks.images_to_model.provenance import describe_settings
from image_to_bricks.images_to_model.shape_fit import (
    SOURCE_SHAPE_MODEL,
    SOURCE_UNCHANGED,
    SOURCE_VISUAL_HULL,
    ShapeFitSettings,
    build_fit_pictures,
    fit_shape,
    turn_to_front_camera,
)
from image_to_bricks.images_to_model.type_aliases import BoolArray, JsonDict
from image_to_bricks.images_to_model.view_geometry import DIRECTIONS, project_vertices
from image_to_bricks.images_to_model.voxel_solid import (
    SCREEN_AXIS_BY_DIRECTION,
    build_block,
    carve_solid,
    count_voxels,
    draw_solid_outline,
    keep_largest_piece,
    stretch_solid,
)

PICTURE_SIZE = 120
FACES_LIMIT = 500
SMALL_SETTINGS = ShapeFitSettings(cells_high=48)  # coarse voxels keep the tests fast


def draw_ellipse(width_share: float, height_share: float, hole_share: float = 0.0) -> BoolArray:
    """Mask [rows, columns] of a centred ellipse (radii as shares of half the picture), with a centred elliptic hole
    of hole_share of its radii."""
    rows, columns = np.mgrid[0:PICTURE_SIZE, 0:PICTURE_SIZE] + 0.5
    half = PICTURE_SIZE / 2
    distance = ((columns - half) / (width_share * half)) ** 2 + ((rows - half) / (height_share * half)) ** 2
    return np.asarray((distance <= 1) & (distance >= hole_share**2), dtype=bool)


def build_sphere() -> Mesh:
    return build_icosphere(3, 1.0)


def test_the_screen_axes_follow_the_camera_projection() -> None:
    for direction in DIRECTIONS:
        axis, sign = SCREEN_AXIS_BY_DIRECTION[direction]
        point = np.zeros((1, 3))
        point[0, axis] = sign
        screen_x, _, _ = project_vertices(point, direction)
        assert screen_x[0] == 1.0, f"{direction}: screen x runs along axis {axis} with sign {sign}"


def test_a_block_fills_a_rectangle_picture_of_the_same_proportions() -> None:
    mask = np.zeros((PICTURE_SIZE, PICTURE_SIZE), dtype=bool)
    mask[20:100, 40:80] = True  # 40 wide, 80 tall
    block = build_block((10, 20, 30), 0.1)
    assert np.array_equal(draw_solid_outline(block, "+z", mask), mask)


def test_stretching_scales_the_length_about_the_centre() -> None:
    block = build_block((4, 6, 10), 0.5)
    stretched = stretch_solid(block, 2, 2.0)
    assert stretched.occupied.shape == (4, 6, 20) and count_voxels(stretched) == 2 * count_voxels(block)
    centre_before = block.origin[2] + (10 - 1) * 0.5 / 2
    centre_after = stretched.origin[2] + (20 - 1) * 0.5 / 2
    assert np.isclose(centre_before, centre_after)


def test_carving_by_a_disc_leaves_a_cylinder_in_one_piece() -> None:
    disc = draw_ellipse(0.8, 0.8)
    cylinder = carve_solid(build_block((30, 30, 20), 0.1), "+z", disc, 0)
    front = draw_solid_outline(cylinder, "+z", disc)
    assert np.logical_and(front, disc).sum() / np.logical_or(front, disc).sum() > 0.95
    assert cylinder.occupied[:, :, 0].sum() == cylinder.occupied[:, :, -1].sum(), "the same disc all along z"
    assert np.array_equal(keep_largest_piece(cylinder.occupied), cylinder.occupied)


def test_only_the_largest_piece_is_kept() -> None:
    occupied = np.zeros((6, 6, 6), dtype=bool)
    occupied[0:3, 0:3, 0:3] = True
    occupied[5, 5, 5] = True
    assert keep_largest_piece(occupied).sum() == 27


def test_the_mesh_is_turned_so_that_the_front_camera_stands_at_plus_z() -> None:
    tip = Mesh(np.array([[0.0, 0.0, -1.0], [1.0, 0.0, 0.0]]), np.array([[0, 1, 0]]))
    assert np.allclose(turn_to_front_camera(tip, "-z").vertices[0], [0.0, 0.0, 1.0])
    assert np.allclose(turn_to_front_camera(tip, "+x").vertices[1], [0.0, 0.0, 1.0])
    assert np.array_equal(turn_to_front_camera(tip, "+z").vertices, tip.vertices)


def test_a_closed_mesh_is_stretched_to_a_longer_side_picture() -> None:
    require_scikit_image()
    pictures = build_fit_pictures({"front": draw_ellipse(0.4, 0.4), "left": draw_ellipse(0.8, 0.4)})
    result = fit_shape(build_sphere(), pictures, SMALL_SETTINGS, is_closed=True)
    left = result.report["pictures"]["left"]
    assert result.changed and result.report["source"] == SOURCE_SHAPE_MODEL
    assert 1.8 < left["stretch"] < 2.2 and left["used"] and left["iou_after_stretch"] > left["iou_before"]
    assert min(result.report["iou"].values()) > 0.85, result.report["iou"]
    assert count_pieces(result.mesh.faces) == 1 and check_watertight(result.mesh.faces)["watertight"]


def test_a_side_picture_of_another_pose_is_skipped_with_a_warning() -> None:
    require_scikit_image()
    ring = draw_ellipse(0.8, 0.4, hole_share=0.8)  # matches no stretched sphere
    pictures = build_fit_pictures({"front": draw_ellipse(0.4, 0.4), "right": ring})
    result = fit_shape(build_sphere(), pictures, SMALL_SETTINGS, is_closed=True)
    assert result.report["pictures"]["front"]["used"] and not result.report["pictures"]["right"]["used"]
    assert result.report["iou"]["right"] < SMALL_SETTINGS.min_iou, "the skipped picture did not cut the body"
    assert count_pieces(result.mesh.faces) == 1
    warnings = [line for line in result.messages if line.startswith("WARNING")]
    assert len(warnings) == 1 and "skips the right picture" in warnings[0] and "same pose" in warnings[0]


def test_a_closed_mesh_no_picture_matches_is_kept_as_it_is() -> None:
    ring = draw_ellipse(0.8, 0.4, hole_share=0.8)
    pictures = build_fit_pictures({"front": ring, "left": ring})
    result = fit_shape(build_sphere(), pictures, SMALL_SETTINGS, is_closed=True)
    assert not result.changed and result.report["source"] == SOURCE_UNCHANGED
    assert np.array_equal(result.mesh.vertices, build_sphere().vertices)
    assert sum(line.startswith("WARNING") for line in result.messages) == 2


def test_an_open_mesh_becomes_the_visual_hull_of_the_pictures() -> None:
    require_scikit_image()
    pictures = build_fit_pictures({"front": draw_ellipse(0.3, 0.8), "right": draw_ellipse(0.9, 0.5)})
    result = fit_shape(build_sphere(), pictures, SMALL_SETTINGS, is_closed=False)
    assert result.changed and result.report["source"] == SOURCE_VISUAL_HULL
    assert min(result.report["iou"].values()) > 0.85, result.report["iou"]
    assert count_pieces(result.mesh.faces) == 1 and check_watertight(result.mesh.faces)["watertight"]
    assert result.messages[0].startswith("Shape fit: the pictures' outlines (visual hull")


def test_an_open_mesh_without_a_side_picture_is_kept_with_a_warning() -> None:
    pictures = build_fit_pictures({"front": draw_ellipse(0.3, 0.8), "back": draw_ellipse(0.3, 0.8)})
    result = fit_shape(build_sphere(), pictures, SMALL_SETTINGS, is_closed=False)
    assert not result.changed and result.report["source"] == SOURCE_UNCHANGED
    assert any("needs a left or right picture" in line for line in result.messages)


def run_shape_fit_pipeline(folder: Path, painter: FakePainter) -> JsonDict:
    engines = build_fake_engines(painter)
    settings = ModelSettings(1.0, FACES_LIMIT, 7, shape_fit=SMALL_SETTINGS)
    with contextlib.redirect_stderr(io.StringIO()):
        return run_with_fakes(write_four_views(folder), folder / "out", settings, engines)


def test_the_pipeline_paints_the_fitted_mesh_facing_plus_z_and_reports_the_fit() -> None:
    require_scikit_image()
    folder = Path(support.make_temp_dir("shape_fit_pipeline"))
    painter = RecordingPainter()
    report = run_shape_fit_pipeline(folder, painter)
    fit = report["shape_fit"]
    assert fit["min_iou"] == SMALL_SETTINGS.min_iou and fit["closed_mesh"]
    assert set(fit["pictures"]) == {"front", "left", "back", "right"}
    assert painter.known_front_directions == ["+z"], "the fitted mesh faces +z: the painter is told"
    assert (folder / "out" / "hero_work" / "fitted.ply").is_file()
    assert report["shape_fit_min_iou"] == SMALL_SETTINGS.min_iou and "shape_fit" in report["seconds"]
    assert describe_settings(report)["shape_fit_min_iou"] == SMALL_SETTINGS.min_iou


def test_the_pipeline_refuses_shape_fit_with_the_front_picture_alone() -> None:
    folder = Path(support.make_temp_dir("shape_fit_front_only"))
    views = folder / "views"
    views.mkdir(parents=True)
    save_view(views, "front", 64, transparent=True)
    with assert_raises(ValueError, "needs a left, back or right picture"):
        run_with_fakes(views, folder / "out", ModelSettings(1.0, FACES_LIMIT, shape_fit=ShapeFitSettings()))
    assert not (folder / "out").exists(), "nothing is written for rejected settings"


def test_the_command_line_rejects_bad_shape_fit_options_before_loading_any_model() -> None:
    folder = Path(support.make_temp_dir("shape_fit_cli"))
    base = ["--output", str(folder / "o.glb"), "--height", "1"]
    front_only = folder / "front_only"
    front_only.mkdir()
    save_view(front_only, "front", 64, transparent=True)

    def refuse_to_load() -> Engines:
        raise AssertionError("models must not load for bad shape options")

    views = ["--views", str(write_views(folder))]
    for extra, message in (
        ([*views, "--shape-fit-min-iou", "0.6"], "--shape-fit-min-iou needs --shape-fit"),
        ([*views, "--shape-fit", "--shape-fit-min-iou", "1.5"], "must be <= 1"),
        ([*views, "--shape-fit", "--shape-fit-min-iou", "0"], "must be > 0"),
        (["--views", str(front_only), "--shape-fit"], "needs a left, back or right picture"),
    ):
        errors = io.StringIO()
        with contextlib.redirect_stderr(errors), assert_raises(SystemExit):
            run_cli([*base, *extra], refuse_to_load)
        assert message in errors.getvalue(), errors.getvalue()
    parsed = build_argument_parser().parse_args([*base, *views])
    assert not parsed.shape_fit and parsed.shape_fit_min_iou is None


def test_the_command_line_logs_the_shape_fit_and_its_result() -> None:
    require_scikit_image()
    folder = Path(support.make_temp_dir("shape_fit_log"))
    errors, printed = io.StringIO(), io.StringIO()
    arguments = ["--views", str(write_views(folder)), "--height", "1", "--output", str(folder / "m.glb")]
    with contextlib.redirect_stderr(errors), contextlib.redirect_stdout(printed):
        code = run_cli(
            [*arguments, "--shape-fit", "--shape-fit-min-iou", "0.5"], lambda: build_fake_engines(FakePainter())
        )
    lines = errors.getvalue().splitlines()
    assert code == 0 and json.loads(printed.getvalue())["shape_fit"]["min_iou"] == 0.5
    assert lines[0] == "Shape fit: one solid that matches the outlines of the front, back, right pictures"
    assert lines[1].startswith("Shape fit: the shape model's"), lines


def test_without_the_option_the_default_path_is_exactly_the_old_one() -> None:
    folder = Path(support.make_temp_dir("shape_fit_default"))
    errors = io.StringIO()
    with contextlib.redirect_stderr(errors):
        report = run_with_fakes(write_views(folder), folder / "out", ModelSettings(1.75, FACES_LIMIT))
    work = folder / "out" / "hero_work"
    assert list(report) == DEFAULT_PATH_KEYS and "shape_fit" not in report["seconds"]
    assert {name: hash_file(work / name) for name in DEFAULT_PATH_HASHES} == DEFAULT_PATH_HASHES
    assert hashlib.sha256(normalise_report_text(report, folder).encode()).hexdigest() == DEFAULT_PATH_REPORT_HASH
    assert errors.getvalue() == "" and not (work / "fitted.ply").exists()


def test_provenance_settings_get_the_minimum_match_only_with_the_option() -> None:
    assert "shape_fit_min_iou" not in describe_settings({"height": 1, "shape_views": ["front"]})
    assert describe_settings({"shape_fit_min_iou": 0.6})["shape_fit_min_iou"] == 0.6


def test_the_cameras_stand_where_the_colour_projection_puts_them_for_a_plus_z_front() -> None:
    mask = np.ones((8, 8), dtype=bool)
    pictures = build_fit_pictures({"right": mask, "front": mask, "left": mask, "back": mask})
    assert list(pictures.masks) == ["front", "left", "back", "right"]
    assert pictures.cameras == {"front": "+z", "left": "+x", "back": "-z", "right": "-x"}


if __name__ == "__main__":
    support.run_tests(globals())
