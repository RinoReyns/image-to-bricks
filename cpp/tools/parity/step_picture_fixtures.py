"""Step pictures of the golden robot (`itb::instructions`, P7.4): every picture `save_outputs` writes before the PDF,
drawn by the Python package from the committed model file parity_data/robot/build_model.model.json: the layer maps,
the sub-assembly maps and views, the four isometric views with their overview and the step views.

One line per picture, in the order Python writes them: `<path> <width> <height>` and, for a picture drawn by
`fast_render.iso_render`, a fourth field, the first 16 hex digits of the sha256 of its scene (`scene_digest`). The
sizes follow from the regions, frames and titles; the digest pins the cells, colours and piece numbers the scene
builders hand to `iso_render`, exactly, while its pixels can differ in the last bit of a corner (numpy's matmul,
ARCHITECTURE.md "Views and maps (P7.3)"). The pictures are drawn with the repository's DejaVu Sans
(view_fixtures.py), so every platform writes the same file.

`python cpp/tools/parity/step_picture_fixtures.py` writes the file; with `--check` it finds a stale one."""

import argparse
import contextlib
import hashlib
import io
import sys
import tempfile
from collections.abc import Callable, Iterator
from pathlib import Path
from typing import Any

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))  # cpp/tools, for the package parity
sys.path.insert(0, str(Path(__file__).resolve().parents[3]))  # the project folder, for image_to_bricks

import numpy as np
from numpy.typing import NDArray
from parity.view_fixtures import PARITY_DATA_DIR, load_model, use_repository_font
from PIL import Image

from image_to_bricks.analysis.build_order import plan_build
from image_to_bricks.instructions import fast_render as fr
from image_to_bricks.instructions import outputs_handler, subassembly_pages

PICTURES_FILE = PARITY_DATA_DIR / "views" / "robot_step_pictures.txt"
MODEL_NAME = "robot"
LAYERS_FOLDER = "layers"
DIGEST_HEX_DIGITS = 16
FILE_HEADER = (
    "# Step pictures Python draws for the golden robot (path, width, height, scene sha256 prefix):"
    " cpp/tools/parity/step_picture_fixtures.py\n"
)


def scene_digest(grid_zyx: NDArray[Any], colours_zyx: NDArray[Any], piece_ids_zyx: NDArray[Any] | None) -> str:
    """sha256 prefix of a scene: its shape (three little-endian uint32), its cells (one byte each, [z, y, x]), then
    the colour (3 bytes) and the piece number (little-endian int32, 0 without numbers) of every filled cell. The
    colours and numbers of empty cells are left out: iso_render never reads them."""
    filled = np.asarray(grid_zyx, dtype=bool)
    numbers = np.zeros(filled.shape, np.int32) if piece_ids_zyx is None else np.asarray(piece_ids_zyx)
    scene_bytes = (
        np.array(filled.shape, "<u4").tobytes()
        + filled.astype(np.uint8).tobytes()
        + np.ascontiguousarray(colours_zyx[filled], dtype=np.uint8).tobytes()
        + numbers[filled].astype("<i4").tobytes()
    )
    return hashlib.sha256(scene_bytes).hexdigest()[:DIGEST_HEX_DIGITS]


@contextlib.contextmanager
def _recorded_pictures(folder: Path, lines: list[str]) -> Iterator[None]:
    """While active, `iso_render` notes the digest of each scene and saving a picture adds its line instead of
    writing the file."""
    digest_by_picture: dict[int, str] = {}
    real_iso_render = fr.iso_render

    def recording_iso_render(
        grid_zyx: NDArray[Any], colors_zyx: NDArray[Any], iso: fr.IsoView | None = None
    ) -> Image.Image:
        image = real_iso_render(grid_zyx, colors_zyx, iso)
        piece_ids = None if iso is None else iso.piece_ids_zyx
        digest_by_picture[id(image)] = scene_digest(grid_zyx, colors_zyx, piece_ids)
        return image

    def recording_save(image: Image.Image, path: str) -> None:
        fields = [Path(path).relative_to(folder).as_posix(), str(image.width), str(image.height)]
        digest = digest_by_picture.pop(id(image), None)  # popped: a later picture can reuse the id
        if digest is not None:
            fields.append(digest)
        lines.append(" ".join(fields))

    patches: list[tuple[Any, str, Callable[..., Any]]] = [
        (fr, "iso_render", recording_iso_render),
        (Image.Image, "save", recording_save),
    ]
    originals = [(owner, name, getattr(owner, name)) for owner, name, _ in patches]
    for owner, name, replacement in patches:
        setattr(owner, name, replacement)
    try:
        yield
    finally:
        for owner, name, original in originals:
            setattr(owner, name, original)


def picture_lines() -> list[str]:
    """The lines of the fixture, in the order `save_outputs` writes the pictures (it also writes the CSVs first)."""
    use_repository_font()
    model = load_model()
    plan = plan_build(model.bricks)
    lines: list[str] = []
    with tempfile.TemporaryDirectory() as temporary, contextlib.redirect_stdout(io.StringIO()):
        folder = Path(temporary)
        layers = folder / LAYERS_FOLDER
        with _recorded_pictures(folder, lines):
            outputs_handler.generate_build_layers(model, str(layers), show_layer_below=True, plan=plan)
            subassembly_pages.generate_subassembly_images(model, plan, str(layers / "subassemblies"))
            outputs_handler.generate_isometric_view_set(model, str(layers), MODEL_NAME)
            outputs_handler.generate_cumulative_layer_renders(model, str(layers / "cumulative"), plan)
    return lines


def fixture_text() -> str:
    """The text of the fixture file."""
    return FILE_HEADER + "\n".join(picture_lines()) + "\n"


def main(argv: list[str]) -> int:
    """Write the fixture, or with --check say whether the committed file is up to date; the exit code."""
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="only report whether the committed file is up to date")
    arguments = parser.parse_args(argv)
    text = fixture_text()
    if arguments.check:
        up_to_date = PICTURES_FILE.is_file() and PICTURES_FILE.read_text(encoding="utf-8") == text
        print(f"{PICTURES_FILE}: {'up to date' if up_to_date else 'STALE'}")
        return 0 if up_to_date else 1
    PICTURES_FILE.parent.mkdir(parents=True, exist_ok=True)
    PICTURES_FILE.write_text(text, encoding="utf-8", newline="\n")
    print(f"wrote {PICTURES_FILE}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
