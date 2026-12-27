"""Pictures -> coloured, cleaned, scaled GLB with its licence package. Every model is passed in through Engines.

Steps: cut out (cutout.py) -> shape (TRELLIS.2: the front picture, --shape-view's (shape_view.py) or --shape-views'
together (multi_view_shape.py)) -> clean (clean.py) -> with --shape-fit: one solid fitted to every picture's outline,
cleaned again (shape_fit.py) -> colour from all pictures (projection.py) -> place and scale (place.py) -> licence
package (provenance.py). Intermediate files and report.json go to the work folder.
"""

import json
import sys
import time
from collections.abc import Iterator
from contextlib import contextmanager
from dataclasses import dataclass
from pathlib import Path

import numpy as np
from PIL import Image

from image_to_bricks.images_to_model.clean import clean_mesh
from image_to_bricks.images_to_model.cutout import cut_out_image
from image_to_bricks.images_to_model.engines import ColouredModel, Engines, MultiViewShapeGenerator
from image_to_bricks.images_to_model.mesh import Mesh, write_ply
from image_to_bricks.images_to_model.multi_view_shape import (
    MultiViewShape,
    check_shape_views_given,
    describe_multi_view_report,
)
from image_to_bricks.images_to_model.place import apply_placement, compute_placement, measure_mesh
from image_to_bricks.images_to_model.projection import FRONT_DIRECTION
from image_to_bricks.images_to_model.provenance import ENGINE_NAME, list_restricted_modules, package_output
from image_to_bricks.images_to_model.shape_fit import ShapeFitSettings, check_shape_fit_views, run_shape_fit
from image_to_bricks.images_to_model.shape_view import (
    DEGREES_PER_QUARTER_TURN,
    check_shape_view,
    count_quarter_turns_to_front,
    find_known_front_direction,
    pick_shape_picture,
    turn_mesh_to_front,
)
from image_to_bricks.images_to_model.type_aliases import JsonDict
from image_to_bricks.images_to_model.view_geometry import split_rgba
from image_to_bricks.images_to_model.views import TEXTURE_ORDER, ViewPictures, load_view_images

DEFAULT_MAX_FACES = 40000
DEFAULT_SEED = 12345
BYTES_PER_GIB = 1024**3
TIME_DIGITS = 2  # seconds in the report
MEMORY_DIGITS = 2  # GiB in the report
PLACEMENT_DIGITS = 6
WORK_FOLDER_SUFFIX = "_work"


@dataclass(frozen=True)
class ModelSettings:
    """height: of the placed model, in GLB units (metres); max_faces: of the cleaned mesh; seed: of the shape model;
    shape_view: the picture that drives the shape (None: the front picture; every picture colours the model);
    multi_view: the pictures that drive the shape together and how (None: one picture); shape_fit: fit one solid to
    every picture's outline after the clean step, and how (None: the cleaned mesh as it is)."""

    height: float
    max_faces: int = DEFAULT_MAX_FACES
    seed: int = DEFAULT_SEED
    shape_view: str | None = None
    multi_view: MultiViewShape | None = None
    shape_fit: ShapeFitSettings | None = None


@dataclass(frozen=True)
class ModelOutput:
    """Where the model goes: the GLB (its licence package is written next to it) and the work folder for cut-outs,
    intermediate meshes and report.json (default: <glb name>_work next to the GLB)."""

    glb_path: Path
    work_folder: Path | None = None

    @property
    def work(self) -> Path:
        """The work folder."""
        if self.work_folder is not None:
            return Path(self.work_folder)
        glb_path = Path(self.glb_path)
        return glb_path.with_name(glb_path.stem + WORK_FOLDER_SUFFIX)


@contextmanager
def timed_step(report: JsonDict, step: str) -> Iterator[None]:
    """Record how long the block takes as report["seconds"][step]."""
    started = time.perf_counter()
    yield
    report["seconds"][step] = round(time.perf_counter() - started, TIME_DIGITS)


def record_peak_memory(report: JsonDict, step: str, engines: Engines) -> None:
    """Peak GPU memory of the step that just ran, in GiB, as report["peak_vram_gib"][step]."""
    report["peak_vram_gib"][step] = round(engines.probe.read_peak_bytes() / BYTES_PER_GIB, MEMORY_DIGITS)


def cut_out_views(
    images: dict[str, Image.Image], engines: Engines, work: Path, report: JsonDict
) -> dict[str, Image.Image]:
    """RGBA cut-out of every picture (saved as cutout_<view>.png); how each was made goes into report["cutouts"]."""
    cutouts, report["cutouts"] = {}, {}
    for name, image in images.items():
        cutouts[name], info = cut_out_image(image, engines.remover)
        report["cutouts"][name] = info.to_json()
        cutouts[name].save(work / f"cutout_{name}.png")
    return cutouts


def run_shape_model(pictures: dict[str, Image.Image], engines: Engines, seed: int, report: JsonDict) -> Mesh:
    """Raw mesh from the shape model for these pictures; its peak GPU memory goes into report["peak_vram_gib"]."""
    engines.probe.reset()
    generated = engines.shape.generate(pictures, seed)
    record_peak_memory(report, "shape", engines)
    return generated


def generate_shape(cutouts: dict[str, Image.Image], engines: Engines, seed: int, report: JsonDict) -> Mesh:
    """Raw mesh from the shape model; the pictures it used go into report["shape_views"]."""
    report["shape_views"] = [name for name in cutouts if name in engines.shape.view_names]
    return run_shape_model(cutouts, engines, seed, report)


def generate_shape_from_view(
    cutouts: dict[str, Image.Image], shape_view: str, engines: Engines, seed: int, report: JsonDict
) -> Mesh:
    """Raw mesh from the shape model for the shape_view picture alone, turned to face front like a mesh made from the
    front picture. The choice goes into report["shape_views"], report["shape_view"] and report["shape_turn_degrees"]."""
    report["shape_views"] = [shape_view]
    report["shape_view"] = shape_view
    report["shape_turn_degrees"] = count_quarter_turns_to_front(shape_view) * DEGREES_PER_QUARTER_TURN
    generated = run_shape_model(pick_shape_picture(cutouts, shape_view), engines, seed, report)
    return turn_mesh_to_front(generated, shape_view)


def generate_shape_from_views(
    cutouts: dict[str, Image.Image], multi_view: MultiViewShape, engines: Engines, seed: int, report: JsonDict
) -> Mesh:
    """Raw mesh from the shape model for several pictures at once (it faces the front picture, nothing is turned).
    The choice goes into report["shape_views"] and the keys of describe_multi_view_report. Raises ValueError when the
    shape model takes one picture only."""
    if not isinstance(engines.shape, MultiViewShapeGenerator):
        raise ValueError(f"--shape-views: the shape model {type(engines.shape).__name__} takes one picture only")
    report["shape_views"] = list(multi_view.views)
    report.update(describe_multi_view_report(multi_view))
    engines.probe.reset()
    pictures = {name: cutouts[name] for name in multi_view.views}
    generated = engines.shape.generate_from_views(pictures, seed, multi_view.mode)
    record_peak_memory(report, "shape", engines)
    return generated


def make_shape(cutouts: dict[str, Image.Image], settings: ModelSettings, engines: Engines, report: JsonDict) -> Mesh:
    """The shape mesh: from the front picture as always, from settings.shape_view, or from settings.multi_view's
    pictures together."""
    if settings.multi_view is not None:
        return generate_shape_from_views(cutouts, settings.multi_view, engines, settings.seed, report)
    if settings.shape_view is None:
        return generate_shape(cutouts, engines, settings.seed, report)
    return generate_shape_from_view(cutouts, settings.shape_view, engines, settings.seed, report)


def fit_shape_to_pictures(
    cleaned: Mesh, cutouts: dict[str, Image.Image], settings: ModelSettings, engines: Engines, report: JsonDict
) -> Mesh:
    """--shape-fit: the cleaned mesh fitted to every picture's outline (shape_fit.py), facing FRONT_DIRECTION, and
    cleaned again when it changed. Its report goes into report["shape_fit"] (with the second clean's counts under
    "clean"), its log lines (WARNING lines included) to stderr."""
    if settings.shape_fit is None:
        raise ValueError("fit_shape_to_pictures needs settings.shape_fit")
    masks = {name: split_rgba(cutout)[1] for name, cutout in cutouts.items()}
    is_closed = bool(report["clean"]["watertight"]) and report["clean"]["pieces_out"] == 1
    known_front = find_known_front_direction(settings.shape_view)
    result = run_shape_fit(cleaned, masks, known_front, settings.shape_fit, is_closed=is_closed)
    for message in result.messages:
        print(message, file=sys.stderr, flush=True)
    fitted = result.mesh
    if result.changed:
        fitted, result.report["clean"] = clean_mesh(result.mesh, settings.max_faces, engines.simplify)
    report["shape_fit"] = result.report
    return fitted


def make_model_mesh(
    cleaned: Mesh, cutouts: dict[str, Image.Image], settings: ModelSettings, engines: Engines, report: JsonDict
) -> tuple[Mesh, str | None]:
    """The mesh to colour and its known front direction (None: the painter finds it): the cleaned mesh, or with
    --shape-fit the fitted one (timed as report["seconds"]["shape_fit"], written as fitted.ply)."""
    if settings.shape_fit is None:
        return cleaned, find_known_front_direction(settings.shape_view)
    with timed_step(report, "shape_fit"):
        fitted = fit_shape_to_pictures(cleaned, cutouts, settings, engines, report)
    write_ply(fitted, Path(report["work_dir"]) / "fitted.ply")
    return fitted, FRONT_DIRECTION


def colour_mesh(
    cleaned: Mesh,
    cutouts: dict[str, Image.Image],
    engines: Engines,
    report: JsonDict,
    known_front_direction: str | None = None,
) -> ColouredModel:
    """The cleaned mesh coloured from all pictures (summed in TEXTURE_ORDER); the painter's info goes into
    report["painter"]. known_front_direction is handed to the painter only when it is given."""
    engines.probe.reset()
    texture_views = {name: cutouts[name] for name in TEXTURE_ORDER if name in cutouts}
    if known_front_direction is None:
        coloured = engines.painter.paint(cleaned, texture_views)
    else:
        coloured = engines.painter.paint(cleaned, texture_views, known_front_direction)
    if engines.painter.last_info:
        report["painter"] = engines.painter.last_info
    record_peak_memory(report, "texture", engines)
    report["texture_views"] = list(texture_views)
    return coloured


def place_and_export(
    cleaned: Mesh, coloured: ColouredModel, height: float, output: ModelOutput, report: JsonDict
) -> None:
    """Put both meshes on the floor, centred, `height` tall; write cleaned_placed.ply and the GLB."""
    scale, offset = compute_placement(cleaned.vertices, height)
    placed_clean = Mesh(apply_placement(cleaned.vertices, scale, offset), cleaned.faces)
    write_ply(placed_clean, output.work / "cleaned_placed.ply")
    coloured_vertices = np.asarray(coloured.vertices, dtype=np.float64)
    # placed from its own bounds, so a painter that re-centres or re-scales the mesh still ends up in the same place
    coloured.vertices = apply_placement(coloured_vertices, *compute_placement(coloured_vertices, height))
    glb_path = Path(output.glb_path)
    glb_path.parent.mkdir(parents=True, exist_ok=True)
    coloured.export(str(glb_path))
    report["placement"] = {
        "scale": round(scale, PLACEMENT_DIGITS),
        "offset": [round(float(v), PLACEMENT_DIGITS) for v in offset],
    }
    report["measurements"] = measure_mesh(placed_clean)


def start_report(views: ViewPictures, output: ModelOutput, settings: ModelSettings) -> JsonDict:
    """The report's fixed fields: inputs, outputs, engine and settings (shape_fit_min_iou only with --shape-fit)."""
    report: JsonDict = {
        "views_dir": str(views.source_folder),
        "views": {name: str(path) for name, path in views.files.items()},
        "output": str(output.glb_path),
        "work_dir": str(output.work),
        "engine": ENGINE_NAME,
        "height": settings.height,
        "seed": settings.seed,
        "max_faces": settings.max_faces,
        "seconds": {},
        "peak_vram_gib": {},
    }
    if settings.shape_fit is not None:
        report["shape_fit_min_iou"] = settings.shape_fit.min_iou
    return report


def check_shape_settings(settings: ModelSettings, given_views: dict[str, Path]) -> None:
    """Raises ValueError for a shape_view or multi_view picture that is unknown or not given, both options set, or
    shape_fit with the front picture alone."""
    if settings.shape_view is not None and settings.multi_view is not None:
        raise ValueError("use --shape-view or --shape-views, not both")
    if settings.shape_view is not None:
        check_shape_view(settings.shape_view, given_views)
    if settings.multi_view is not None:
        check_shape_views_given(settings.multi_view.views, given_views)
    if settings.shape_fit is not None:
        check_shape_fit_views(given_views)


def run_pipeline(views: ViewPictures, output: ModelOutput, settings: ModelSettings, engines: Engines) -> JsonDict:
    """Make the model from the pictures. Returns the report (also written to <work>/report.json): counts of every
    step, times, peak GPU memory, placement, measurements and the licence package. Raises cutout.CutOutError for a
    picture whose background cannot be removed, ValueError for shape pictures that are unknown, not given or not
    usable by the shape model (check_shape_settings, generate_shape_from_views)."""
    check_shape_settings(settings, views.files)
    output.work.mkdir(parents=True, exist_ok=True)
    report = start_report(views, output, settings)
    started = time.perf_counter()
    with timed_step(report, "cutout"):
        cutouts = cut_out_views(load_view_images(views), engines, output.work, report)
    with timed_step(report, "shape"):
        generated = make_shape(cutouts, settings, engines, report)
    write_ply(generated, output.work / "generated.ply")
    with timed_step(report, "clean"):
        cleaned, report["clean"] = clean_mesh(generated, settings.max_faces, engines.simplify)
    write_ply(cleaned, output.work / "cleaned.ply")
    model_mesh, known_front = make_model_mesh(cleaned, cutouts, settings, engines, report)
    with timed_step(report, "texture"):
        coloured = colour_mesh(model_mesh, cutouts, engines, report, known_front)
    with timed_step(report, "place_export"):
        place_and_export(model_mesh, coloured, settings.height, output, report)
    report["package"] = package_output(report, views, list_restricted_modules())
    report["seconds"]["total"] = round(time.perf_counter() - started, TIME_DIGITS)
    report["peak_vram_gib"]["max"] = max(report["peak_vram_gib"].values())
    (output.work / "report.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    return report
