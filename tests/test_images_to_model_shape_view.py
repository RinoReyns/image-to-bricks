"""--shape-view: the chosen picture reaches the shape model, every picture still colours the model, the mesh is turned
to face front, bad names are rejected, and without the option nothing changes (pinned output of the default path)."""

import contextlib
import hashlib
import io
import json
import shutil
from pathlib import Path

import numpy as np
import support
from images_to_model_fakes import (
    FakeColouredModel,
    FakePainter,
    FakeProbe,
    FakeRemover,
    build_fake_engines,
    simplify_to_coarser_ellipsoid,
)
from images_to_model_helpers import assert_raises, build_asymmetric_figure, render_four_views
from PIL import Image
from test_images_to_model_pipeline import save_view, write_views

from image_to_bricks.images_to_model.cli import build_argument_parser, run_cli
from image_to_bricks.images_to_model.engines import Engines
from image_to_bricks.images_to_model.mesh import Mesh
from image_to_bricks.images_to_model.pipeline import ModelOutput, ModelSettings, run_pipeline
from image_to_bricks.images_to_model.projection import ProjectionPainter
from image_to_bricks.images_to_model.provenance import describe_settings
from image_to_bricks.images_to_model.shape_view import (
    check_shape_view,
    count_quarter_turns_to_front,
    describe_shape_choice,
    turn_mesh_to_front,
    turn_vertices,
)
from image_to_bricks.images_to_model.type_aliases import JsonDict
from image_to_bricks.images_to_model.views import VIEW_NAMES, find_views_in_folder

VIEW_SIZES = {"front": 64, "left": 56, "back": 48, "right": 40}  # picture sizes tell the views apart
NOSE_TIP = (0.0, 0.5, 1.0)  # a character facing +z: nose tip in front of the body
BODY_TOP = (0.0, 1.0, 0.0)
# where the nose points in a mesh a shape model builds from each picture (the mesh faces that picture's camera):
# the left picture is taken from +x, so the nose (+z) appears at screen left = -x, and so on
RAW_NOSE_BY_VIEW = {"left": (-1.0, 0.5, 0.0), "right": (1.0, 0.5, 0.0), "back": (0.0, 0.5, -1.0)}
# new x = a * x + b * z, new z = c * x + d * z: the figure turned so that its nose (+z) points to RAW_NOSE_BY_VIEW
HORIZONTAL_TURN_BY_VIEW = {
    "left": (0.0, -1.0, 1.0, 0.0),
    "right": (0.0, 1.0, -1.0, 0.0),
    "back": (-1.0, 0.0, 0.0, -1.0),
}
DEFAULT_PATH_KEYS = [
    "views_dir", "views", "output", "work_dir", "engine", "height", "seed", "max_faces", "seconds", "peak_vram_gib",
    "cutouts", "shape_views", "clean", "painter", "texture_views", "placement", "measurements", "package",
]  # fmt: skip
# sha256 of the default path with fake engines, recorded with the code before --shape-view existed
DEFAULT_PATH_HASHES = {
    "generated.ply": "eee94a62bc77b2d9375bb6a106344dcfa15e34d9330b327777d1ab3db8fa59bc",
    "cleaned.ply": "2db0cafeaa2c241ede447432a740d4be54023128e5715c1e0f2ff11a7273089f",
    "cleaned_placed.ply": "8aeede5f4e62de7d5fba03796bafd1c9b7abdbb1eeaaa00a93e3d07a0ac397d3",
}
DEFAULT_PATH_REPORT_HASH = "e3d71c6dc571da0113b5db00bd9f142755f8f652bfadf515f3d8f45ff424868b"
FIGURE_FACES_LIMIT = 100000  # no face reduction: the clean step keeps the figure's nose


class RecordingShapeGenerator:
    """Records the pictures it gets; returns a mesh (a copy of `mesh`, or built from the first picture)."""

    view_names: tuple[str, ...] = ("front",)

    def __init__(self, mesh: Mesh) -> None:
        self.mesh = mesh
        self.received_sizes: list[dict[str, tuple[int, int]]] = []
        self.received_seeds: list[int] = []

    def generate(self, images: dict[str, Image.Image], seed: int) -> Mesh:
        """The fixed mesh."""
        self.received_seeds.append(seed)
        self.received_sizes.append({name: image.size for name, image in images.items()})
        return Mesh(self.mesh.vertices.copy(), self.mesh.faces.copy())


class RecordingPainter(FakePainter):
    """Records the names and sizes of the pictures it gets."""

    def __init__(self) -> None:
        super().__init__()
        self.view_names: list[str] = []

    def paint(
        self, mesh: Mesh, views: dict[str, Image.Image], known_front_direction: str | None = None
    ) -> FakeColouredModel:
        """Remember the views, paint like FakePainter."""
        self.view_names = list(views)
        return super().paint(mesh, views, known_front_direction)


def write_four_views(folder: Path) -> Path:
    """views/ with front, left, back and right pictures of different sizes (all transparent cut-outs)."""
    views = folder / "views"
    views.mkdir(parents=True)
    for name, size in VIEW_SIZES.items():
        save_view(views, name, size, transparent=True)
    return views


def replace_folder_in_text(value: object, folder: Path) -> object:
    """Walk a report value: in each text, the folder becomes TMP and backslashes become slashes (Windows paths)."""
    if isinstance(value, str):
        return value.replace("\\", "/").replace(folder.as_posix(), "TMP")
    if isinstance(value, dict):
        return {key: replace_folder_in_text(item, folder) for key, item in value.items()}
    if isinstance(value, list):
        return [replace_folder_in_text(item, folder) for item in value]
    return value


def normalise_report_text(report: JsonDict, folder: Path) -> str:
    """The report without timings, with the temporary folder as TMP, so the text is the same on every machine."""
    kept = {key: value for key, value in report.items() if key != "seconds"}
    return json.dumps(replace_folder_in_text(kept, folder), indent=2)


def hash_file(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def run_with_fakes(
    views_folder: Path, work_folder: Path, settings: ModelSettings, engines: Engines | None = None
) -> JsonDict:
    return run_pipeline(
        find_views_in_folder(views_folder),
        ModelOutput(work_folder / "hero.glb"),
        settings,
        engines or build_fake_engines(FakePainter()),
    )


def test_the_chosen_picture_alone_reaches_the_shape_model() -> None:
    folder = Path(support.make_temp_dir("shape_view_input"))
    generator = RecordingShapeGenerator(build_asymmetric_figure()[0])
    engines = build_fake_engines(RecordingPainter())
    engines.shape = generator
    report = run_with_fakes(
        write_four_views(folder), folder / "out", ModelSettings(1.0, FIGURE_FACES_LIMIT, 7, "right"), engines
    )
    assert generator.received_seeds == [7]
    assert generator.received_sizes == [{"front": (40, 40)}]  # the right picture (40 px) in the picture slot
    assert (
        report["shape_views"] == ["right"] and report["shape_view"] == "right" and report["shape_turn_degrees"] == 270
    )


def test_every_picture_still_colours_the_model() -> None:
    folder = Path(support.make_temp_dir("shape_view_colour"))
    painter = RecordingPainter()
    engines = build_fake_engines(painter)
    engines.shape = RecordingShapeGenerator(build_asymmetric_figure()[0])
    report = run_with_fakes(
        write_four_views(folder), folder / "out", ModelSettings(1.0, FIGURE_FACES_LIMIT, 7, "left"), engines
    )
    assert painter.view_names == ["front", "back", "left", "right"] and report["texture_views"] == painter.view_names
    assert painter.known_front_directions == ["+z"], "the turned mesh faces +z: the painter is told, not left to guess"
    assert painter.image_sizes == [(64, 64), (48, 48), (56, 56), (40, 40)]


def test_the_quarter_turns_follow_the_camera_positions() -> None:
    assert {name: count_quarter_turns_to_front(name) for name in VIEW_NAMES} == {
        "front": 0,
        "left": 1,
        "back": 2,
        "right": 3,
    }


def test_a_mesh_made_from_each_side_picture_is_turned_to_face_front() -> None:
    body_and_nose = np.array([NOSE_TIP, BODY_TOP])
    for view, raw_nose in RAW_NOSE_BY_VIEW.items():
        raw = Mesh(np.array([raw_nose, BODY_TOP]), np.array([[0, 1, 0]]))
        turned = turn_mesh_to_front(raw, view).vertices
        assert np.array_equal(turned, body_and_nose), f"{view}: nose should face +z, got {turned.tolist()}"


def test_turning_is_exact_and_leaves_the_input_alone() -> None:
    vertices = np.array([[0.1, 0.2, 0.3], [-0.7, 0.9, 0.05]])
    original = vertices.copy()
    assert np.array_equal(turn_vertices(vertices, 0), original) and np.array_equal(vertices, original)
    assert np.array_equal(turn_vertices(turn_vertices(vertices, 1), 3), original)
    assert np.array_equal(turn_vertices(vertices, 2), original * np.array([-1.0, 1.0, -1.0]))
    assert np.array_equal(turn_mesh_to_front(Mesh(vertices, np.array([[0, 1, 0]])), "front").vertices, original)


def paint_figure_made_from(shape_view: str, *, poor_front_picture: bool = False) -> JsonDict:
    """Run the pipeline with the real colour projection on pictures of a figure facing +z, with a shape model that
    builds the figure the way it would look from the shape_view picture. With poor_front_picture the "front" file is
    a copy of the left view (its outline matches the figure seen from +x, so a painter that guesses the front picture's
    direction would pick +x). Returns the report."""
    folder = Path(support.make_temp_dir(f"shape_view_projection_{shape_view}"))
    figure, colours = build_asymmetric_figure()
    views = folder / "views"
    views.mkdir()
    for name, picture in render_four_views(figure, colours).items():
        picture.save(views / f"{name}.png")
    if poor_front_picture:
        shutil.copyfile(views / "left.png", views / "front.png")  # the "front" picture is really a side view
    x_from_x, x_from_z, z_from_x, z_from_z = HORIZONTAL_TURN_BY_VIEW[shape_view]
    vertices = figure.vertices.copy()
    vertices[:, 0] = x_from_x * figure.vertices[:, 0] + x_from_z * figure.vertices[:, 2]
    vertices[:, 2] = z_from_x * figure.vertices[:, 0] + z_from_z * figure.vertices[:, 2]
    engines = Engines(
        FakeRemover(), RecordingShapeGenerator(Mesh(vertices, figure.faces)), simplify_to_coarser_ellipsoid, FakeProbe()
    )
    engines.painter = ProjectionPainter()
    return run_with_fakes(views, folder / "out", ModelSettings(1.0, FIGURE_FACES_LIMIT, 7, shape_view), engines)


def test_the_painter_finds_the_front_direction_for_a_shape_from_left_right_and_back() -> None:
    for view in ("left", "right", "back"):
        report = paint_figure_made_from(view)
        assert report["painter"]["front_direction"] == "+z", f"{view}: {report['painter']}"
        assert report["painter"]["views"] == ["back", "front", "left", "right"]


def test_a_front_picture_that_looks_like_a_side_view_does_not_confuse_the_front_direction() -> None:
    for view in ("left", "right", "back"):
        report = paint_figure_made_from(view, poor_front_picture=True)
        assert report["painter"]["front_direction"] == "+z", f"{view}: {report['painter']}"


def test_an_explicit_front_leaves_the_painter_to_find_the_front_direction() -> None:
    folder = Path(support.make_temp_dir("shape_view_front_painter"))
    painter = RecordingPainter()
    engines = build_fake_engines(painter)
    run_with_fakes(write_four_views(folder), folder / "out", ModelSettings(1.0, 500, 7, "front"), engines)
    assert painter.known_front_directions == [None]
    default_painter = RecordingPainter()
    run_with_fakes(
        write_four_views(folder / "b"),
        folder / "b" / "out",
        ModelSettings(1.0, 500),
        build_fake_engines(default_painter),
    )
    assert default_painter.known_front_directions == [None]


def test_an_unknown_or_missing_shape_view_is_rejected_with_a_clear_message() -> None:
    with assert_raises(ValueError, "unknown --shape-view 'top'"):
        check_shape_view("top", ("front",))
    with assert_raises(ValueError, "needs the left picture"):
        check_shape_view("left", ("front", "back"))
    folder = Path(support.make_temp_dir("shape_view_missing"))
    views = write_views(folder)  # front, back, right
    with assert_raises(ValueError, "needs the left picture"):
        run_with_fakes(views, folder / "out", ModelSettings(1.0, 500, 7, "left"))
    assert not (folder / "out").exists(), "nothing is written for a rejected view"


def test_the_command_line_rejects_bad_shape_views_before_loading_any_model() -> None:
    folder = Path(support.make_temp_dir("shape_view_cli"))
    views = write_views(folder)
    base = ["--views", str(views), "--output", str(folder / "o.glb"), "--height", "1"]

    def refuse_to_load() -> Engines:
        raise AssertionError("models must not load for a bad --shape-view")

    for shape_view, message in (("top", "invalid choice"), ("left", "needs the left picture")):
        errors = io.StringIO()
        with contextlib.redirect_stderr(errors), assert_raises(SystemExit):
            run_cli([*base, "--shape-view", shape_view], refuse_to_load)
        assert message in errors.getvalue(), errors.getvalue()
    assert build_argument_parser().parse_args([*base, "--shape-view", "right"]).shape_view == "right"
    assert build_argument_parser().parse_args(base).shape_view is None


def test_the_command_line_logs_one_line_for_the_shape_picture_only_with_the_option() -> None:
    folder = Path(support.make_temp_dir("shape_view_log"))
    views = write_views(folder)
    base = ["--views", str(views), "--height", "1", "--max-faces", "500"]
    logs: dict[str, str] = {}
    for label, extra in (("default", []), ("right", ["--shape-view", "right"])):
        errors, printed = io.StringIO(), io.StringIO()
        with contextlib.redirect_stderr(errors), contextlib.redirect_stdout(printed):
            code = run_cli(
                [*base, "--output", str(folder / f"{label}.glb"), *extra], lambda: build_fake_engines(FakePainter())
            )
        assert code == 0 and json.loads(printed.getvalue())["height"] == 1.0, "stdout stays the JSON report"
        logs[label] = errors.getvalue()
    assert logs["default"] == ""
    assert logs["right"].splitlines() == [describe_shape_choice("right", ("front", "back", "right"))]
    assert "Shape from the right picture" in logs["right"] and "colour from: front, back, right" in logs["right"]


def test_without_the_option_the_default_path_is_exactly_the_old_one() -> None:
    folder = Path(support.make_temp_dir("shape_view_default"))
    report = run_with_fakes(write_views(folder), folder / "out", ModelSettings(1.75, 500))
    work = folder / "out" / "hero_work"
    assert list(report) == DEFAULT_PATH_KEYS, "no key added, renamed or reordered"
    assert report["shape_views"] == ["front", "back", "right"]  # what the fake shape model uses, as before
    assert {name: hash_file(work / name) for name in DEFAULT_PATH_HASHES} == DEFAULT_PATH_HASHES
    assert (folder / "out" / "hero.glb").read_bytes()[:4] == b"glTF"  # the GLB carries a timestamp: not hashed
    assert hashlib.sha256(normalise_report_text(report, folder).encode()).hexdigest() == DEFAULT_PATH_REPORT_HASH


def test_an_explicit_front_changes_no_mesh_and_only_adds_report_keys() -> None:
    folder = Path(support.make_temp_dir("shape_view_front"))
    default = run_with_fakes(write_views(folder / "a"), folder / "a" / "out", ModelSettings(1.75, 500))
    explicit = run_with_fakes(write_views(folder / "b"), folder / "b" / "out", ModelSettings(1.75, 500, 12345, "front"))
    for name in DEFAULT_PATH_HASHES:
        assert hash_file(folder / "a" / "out" / "hero_work" / name) == hash_file(
            folder / "b" / "out" / "hero_work" / name
        )
    assert explicit["shape_turn_degrees"] == 0
    assert [key for key in explicit if key not in default] == ["shape_view", "shape_turn_degrees"]
    assert explicit["measurements"] == default["measurements"] and explicit["clean"] == default["clean"]


def test_provenance_settings_get_shape_view_only_when_it_was_used() -> None:
    settings_keys = ["height", "seed", "max_faces", "shape_views", "texture_views"]
    assert list(describe_settings({"height": 1})) == settings_keys
    with_option = describe_settings({"height": 1, "shape_views": ["right"], "shape_view": "right"})
    assert list(with_option) == [*settings_keys, "shape_view"] and with_option["shape_view"] == "right"


if __name__ == "__main__":
    support.run_tests(globals())
