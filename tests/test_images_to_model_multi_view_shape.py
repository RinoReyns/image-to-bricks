"""--shape-views: the chosen pictures reach the shape model together with the mode, every picture still colours the
model, nothing is turned, bad lists and option mixes are rejected before any model loads, and without the option the
output is exactly the old one (report, meshes, log lines)."""

import contextlib
import hashlib
import io
import json
from pathlib import Path

import numpy as np
import support
from images_to_model_fakes import FakeFrontOnlyShapeGenerator, FakePainter, FakeShapeGenerator, build_fake_engines
from images_to_model_helpers import assert_raises
from PIL import Image
from test_images_to_model_pipeline import write_views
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

from image_to_bricks.images_to_model.cli import build_argument_parser, run_cli
from image_to_bricks.images_to_model.engines import Engines
from image_to_bricks.images_to_model.mesh import Mesh
from image_to_bricks.images_to_model.multi_view_shape import (
    BLEND_MODE,
    BLEND_TEMPERATURE,
    CONCAT_MODE,
    MultiViewShape,
    describe_multi_view_shape,
    parse_shape_views,
)
from image_to_bricks.images_to_model.pipeline import ModelSettings
from image_to_bricks.images_to_model.provenance import describe_settings
from image_to_bricks.images_to_model.type_aliases import JsonDict

FACES_LIMIT = 500


class RecordingMultiViewShapeGenerator(FakeShapeGenerator):
    """The fake ellipsoid; records what generate_from_views gets."""

    def __init__(self) -> None:
        super().__init__()
        self.multi_view_calls: list[tuple[dict[str, tuple[int, int]], int, str]] = []

    def generate_from_views(self, images: dict[str, Image.Image], seed: int, mode: str) -> Mesh:
        """Same ellipsoid as generate."""
        self.multi_view_calls.append(({name: image.size for name, image in images.items()}, seed, mode))
        return self.generate(images, seed)


def run_multi_view(
    folder: Path, multi_view: MultiViewShape, painter: FakePainter | None = None
) -> tuple[JsonDict, Engines]:
    engines = build_fake_engines(painter or FakePainter())
    engines.shape = RecordingMultiViewShapeGenerator()
    settings = ModelSettings(1.0, FACES_LIMIT, 7, None, multi_view)
    return run_with_fakes(write_four_views(folder), folder / "out", settings, engines), engines


def test_the_list_is_put_in_view_order_and_bad_lists_say_how_to_fix_them() -> None:
    assert parse_shape_views("right, front") == ("front", "right")
    assert parse_shape_views("back,left,front,right") == ("front", "left", "back", "right")
    for text, message in (
        ("front,top", "unknown view 'top'"),
        ("front,front", "names a picture twice"),
        ("front", "at least 2 pictures"),
        ("left,right", "must include front"),
    ):
        with assert_raises(ValueError, message):
            parse_shape_views(text)


def test_the_chosen_pictures_and_the_mode_reach_the_shape_model() -> None:
    for mode in (CONCAT_MODE, BLEND_MODE):
        folder = Path(support.make_temp_dir(f"shape_views_{mode}"))
        report, engines = run_multi_view(folder, MultiViewShape(("front", "right"), mode))
        assert isinstance(engines.shape, RecordingMultiViewShapeGenerator)
        assert engines.shape.multi_view_calls == [({"front": (64, 64), "right": (40, 40)}, 7, mode)]
        assert engines.shape.calls == [(["front", "right"], 7)], "generate_from_views is the only shape call"
        assert report["shape_views"] == ["front", "right"] and report["shape_views_mode"] == mode


def test_only_blend_reports_its_temperature() -> None:
    folder = Path(support.make_temp_dir("shape_views_report"))
    concat, _ = run_multi_view(folder / "a", MultiViewShape(("front", "back")))
    blend, _ = run_multi_view(folder / "b", MultiViewShape(("front", "back"), BLEND_MODE))
    assert "shape_blend_temperature" not in concat and blend["shape_blend_temperature"] == BLEND_TEMPERATURE
    assert "shape_view" not in blend and "shape_turn_degrees" not in blend, "nothing is turned"


def test_every_picture_still_colours_the_model_and_the_painter_finds_the_front() -> None:
    folder = Path(support.make_temp_dir("shape_views_colour"))
    painter = RecordingPainter()
    report, _ = run_multi_view(folder, MultiViewShape(("front", "left")), painter)
    assert painter.view_names == ["front", "back", "left", "right"] and report["texture_views"] == painter.view_names
    assert painter.known_front_directions == [None], "the mesh faces the front picture, as on the default path"


def test_a_shape_model_that_takes_one_picture_is_refused() -> None:
    folder = Path(support.make_temp_dir("shape_views_front_only"))
    engines = build_fake_engines(FakePainter())
    engines.shape = FakeFrontOnlyShapeGenerator()
    settings = ModelSettings(1.0, FACES_LIMIT, 7, None, MultiViewShape(("front", "right")))
    with assert_raises(ValueError, "takes one picture only"):
        run_with_fakes(write_four_views(folder), folder / "out", settings, engines)


def test_the_pipeline_refuses_both_shape_options_and_missing_pictures() -> None:
    folder = Path(support.make_temp_dir("shape_views_pipeline_checks"))
    views = write_views(folder)  # front, back, right
    both = ModelSettings(1.0, FACES_LIMIT, 7, "right", MultiViewShape(("front", "right")))
    with assert_raises(ValueError, "not both"):
        run_with_fakes(views, folder / "a", both)
    with assert_raises(ValueError, "needs the left picture"):
        run_with_fakes(views, folder / "b", ModelSettings(1.0, FACES_LIMIT, 7, None, MultiViewShape(("front", "left"))))
    assert not (folder / "a").exists() and not (folder / "b").exists(), "nothing is written for rejected settings"


def test_the_command_line_rejects_bad_shape_views_before_loading_any_model() -> None:
    folder = Path(support.make_temp_dir("shape_views_cli"))
    base = ["--views", str(write_views(folder)), "--output", str(folder / "o.glb"), "--height", "1"]

    def refuse_to_load() -> Engines:
        raise AssertionError("models must not load for bad shape options")

    for extra, message in (
        (["--shape-views", "front,top"], "unknown view 'top'"),
        (["--shape-views", "front,left"], "needs the left picture"),
        (["--shape-views", "front,right", "--shape-view", "right"], "not both"),
        (["--shape-views-mode", "blend"], "--shape-views-mode needs --shape-views"),
        (["--shape-views", "front,right", "--shape-views-mode", "average"], "invalid choice"),
    ):
        errors = io.StringIO()
        with contextlib.redirect_stderr(errors), assert_raises(SystemExit):
            run_cli([*base, *extra], refuse_to_load)
        assert message in errors.getvalue(), errors.getvalue()
    parsed = build_argument_parser().parse_args(base)
    assert parsed.shape_views is None and parsed.shape_views_mode is None


def test_the_command_line_logs_the_shape_pictures_and_reports_the_default_mode() -> None:
    folder = Path(support.make_temp_dir("shape_views_log"))
    errors, printed = io.StringIO(), io.StringIO()
    arguments = ["--views", str(write_views(folder)), "--height", "1", "--max-faces", str(FACES_LIMIT)]
    engines = build_fake_engines(FakePainter())
    engines.shape = RecordingMultiViewShapeGenerator()
    with contextlib.redirect_stderr(errors), contextlib.redirect_stdout(printed):
        code = run_cli([*arguments, "--output", str(folder / "m.glb"), "--shape-views", "right,front"], lambda: engines)
    assert code == 0 and json.loads(printed.getvalue())["shape_views_mode"] == CONCAT_MODE
    expected = describe_multi_view_shape(MultiViewShape(("front", "right")), ("front", "back", "right"))
    assert errors.getvalue().splitlines() == [expected]
    assert expected == "Shape from the front, right pictures together (concat); colour from: front, back, right"


def test_without_the_option_the_default_path_is_exactly_the_old_one() -> None:
    folder = Path(support.make_temp_dir("shape_views_default"))
    report = run_with_fakes(write_views(folder), folder / "out", ModelSettings(1.75, FACES_LIMIT, multi_view=None))
    work = folder / "out" / "hero_work"
    assert list(report) == DEFAULT_PATH_KEYS, "no key added, renamed or reordered"
    assert {name: hash_file(work / name) for name in DEFAULT_PATH_HASHES} == DEFAULT_PATH_HASHES
    assert hashlib.sha256(normalise_report_text(report, folder).encode()).hexdigest() == DEFAULT_PATH_REPORT_HASH
    errors, printed = io.StringIO(), io.StringIO()
    with contextlib.redirect_stderr(errors), contextlib.redirect_stdout(printed):
        arguments = ["--views", str(write_views(folder / "cli")), "--output", str(folder / "cli.glb"), "--height", "1"]
        run_cli(arguments, lambda: build_fake_engines(FakePainter()))
    assert errors.getvalue() == "", "the default path logs nothing new"


def test_provenance_settings_get_the_mode_only_when_it_was_used() -> None:
    settings_keys = ["height", "seed", "max_faces", "shape_views", "texture_views"]
    assert list(describe_settings({"height": 1, "shape_views": ["front"]})) == settings_keys
    blend = describe_settings(
        {"shape_views": ["front", "right"], "shape_views_mode": "blend", "shape_blend_temperature": 2.0}
    )
    assert list(blend) == [*settings_keys, "shape_views_mode", "shape_blend_temperature"]
    assert blend["shape_views"] == ["front", "right"] and np.isclose(blend["shape_blend_temperature"], 2.0)


if __name__ == "__main__":
    support.run_tests(globals())
