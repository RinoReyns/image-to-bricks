"""Picture sizes of the views and maps of the golden robot (`itb::instructions`, P7.3): the four elevation views
(instructions/elevation.py `render_view`, no margin) and every layer map of the build (instructions/build_maps.py
`draw_build_layer_map`, the layer below hatched, the region around the pieces with one stud of margin), drawn from the
committed model file parity_data/robot/build_model.model.json.

The fixture is only the size of each picture in pixels, one line per picture (`<name> <width> <height>`): the sizes
follow from the models, the legend wrap and the margins, so a wrong region, margin or legend height shows up, while the
pixels of the text (stb_truetype is not FreeType) are checked by the unit tests against small Pillow pictures. The
pictures are drawn with the DejaVu Sans file of the repository (assets/fonts), not the font Pillow finds on the
machine, so every platform writes the same file.

`python cpp/tools/parity/view_fixtures.py` writes the file; with `--check` it finds a stale one."""

import argparse
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))  # cpp/tools, for the package parity
sys.path.insert(0, str(Path(__file__).resolve().parents[3]))  # the project folder, for image_to_bricks

from parity.model_json import model_from_json_text
from PIL import Image, ImageFont

from image_to_bricks.analysis.build_order import plan_build
from image_to_bricks.instructions import build_maps, elevation
from image_to_bricks.instructions import fast_render as fr
from image_to_bricks.instructions.view_sides import FIGURE_SIDES
from image_to_bricks.model import LegoModel

CPP_DIR = Path(__file__).resolve().parents[2]
FONT_FILE = CPP_DIR / "assets" / "fonts" / "DejaVuSans.ttf"
PARITY_DATA_DIR = CPP_DIR / "tests" / "parity_data"
MODEL_FILE = PARITY_DATA_DIR / "robot" / "build_model.model.json"
VIEWS_FILE = PARITY_DATA_DIR / "views" / "robot_picture_sizes.txt"
MAP_MARGIN_STUDS = 1
FILE_HEADER = (
    "# Sizes (width height, pixels) of the pictures Python draws for the golden robot:"
    " cpp/tools/parity/view_fixtures.py\n"
)


def use_repository_font() -> None:
    """The legend wraps by the width of its texts, so the pictures need the font that the C++ code draws with."""
    fonts: dict[int, ImageFont.FreeTypeFont] = {}

    def repository_font(size: int) -> ImageFont.FreeTypeFont:
        if size not in fonts:
            fonts[size] = ImageFont.truetype(str(FONT_FILE), size)
        return fonts[size]

    fr.font = repository_font


def load_model() -> LegoModel:
    """The golden robot, from its committed model file."""
    return model_from_json_text(MODEL_FILE.read_text(encoding="utf-8"))


def _size_line(name: str, image: Image.Image) -> str:
    return f"{name} {image.width} {image.height}"


def picture_size_lines(model: LegoModel) -> list[str]:
    """The lines of the fixture: the four views, then the layer maps of the build, lowest layer first."""
    use_repository_font()
    lines = []
    cube = elevation.colour_cube(model.bricks)
    front = getattr(model, "front", None)
    for side in FIGURE_SIDES:
        view = elevation.render_view(cube, side, base_layers=model.base_layers, margin=0, front=front)
        lines.append(_size_line(f"view_{side}", view))
    context = build_maps.build_map_context(model, plan_build(model.bricks), show_layer_below=True)
    for layer in range(model.grid.shape[0]):
        region = build_maps.shown_region(context, layer, MAP_MARGIN_STUDS)
        if region is not None:
            lines.append(_size_line(f"map_{layer}", build_maps.draw_build_layer_map(context, layer, region, "")))
    return lines


def fixture_text() -> str:
    """The text of the fixture file."""
    return FILE_HEADER + "\n".join(picture_size_lines(load_model())) + "\n"


def main(argv: list[str]) -> int:
    """Write the fixture, or with --check say whether the committed file is up to date; the exit code."""
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="only report whether the committed file is up to date")
    arguments = parser.parse_args(argv)
    text = fixture_text()
    if arguments.check:
        up_to_date = VIEWS_FILE.is_file() and VIEWS_FILE.read_text(encoding="utf-8") == text
        print(f"{VIEWS_FILE}: {'up to date' if up_to_date else 'STALE'}")
        return 0 if up_to_date else 1
    VIEWS_FILE.parent.mkdir(parents=True, exist_ok=True)
    VIEWS_FILE.write_text(text, encoding="utf-8", newline="\n")
    print(f"wrote {VIEWS_FILE}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
