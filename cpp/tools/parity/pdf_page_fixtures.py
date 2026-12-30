"""Pages of the instruction PDF (`itb::instructions`, P7.5): what Python's reportlab draws on every page of the PDF
of the golden robot (with the public stock, so with the Own / Buy columns) and of the golden bear (without), built by
`save_outputs` from the committed model files.

The drawing is read from reportlab's own page code, with its numbers written at full precision while the tool runs:
every text (`Tj`), filled rectangle (`re f`), line (`m l S`) and picture (`Do`, named by the file it was read from)
becomes one record, its position on the page in points (`page_records`). One line per page:
`<case> <page> <texts> <pictures> <rectangles> <lines> <digest>`, the digest the first 16 hex digits of the sha256
of the page's records, one per line, in drawing order (`record_digest`). The C++ parity test builds the same records
from its laid-out pages.

`python cpp/tools/parity/pdf_page_fixtures.py` writes the file; with `--check` it finds a stale one."""

import argparse
import contextlib
import hashlib
import io
import re
import sys
import tempfile
from collections.abc import Iterator
from dataclasses import dataclass, field, replace
from pathlib import Path
from typing import Any

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))  # cpp/tools, for the package parity
sys.path.insert(0, str(Path(__file__).resolve().parents[3]))  # the project folder, for image_to_bricks

from parity.model_json import model_from_json_text
from parity.view_fixtures import PARITY_DATA_DIR
from reportlab.pdfbase.pdfmetrics import stringWidth
from reportlab.pdfgen import canvas, pathobject, pdfimages, textobject
from reportlab.platypus import flowables, tables

from image_to_bricks.instructions import outputs_handler
from image_to_bricks.options import OutputOptions
from image_to_bricks.stock import Stock

PAGES_FILE = PARITY_DATA_DIR / "views" / "instruction_pdf_pages.txt"
STOCK_FILE = PARITY_DATA_DIR.parents[2] / "tests" / "fixtures" / "public" / "stock.csv"
CASES = (("robot", True), ("bear", False))  # (golden case, with the public stock)
DIGEST_HEX_DIGITS = 16
PICTURE_MARK = "%itb-picture "  # put into the page code before each picture, with the picture's file
FILE_HEADER = (
    "# What reportlab draws on each page of the instruction PDF (case, page, texts, pictures, rectangles, lines,"
    " sha256 prefix of the records): cpp/tools/parity/pdf_page_fixtures.py\n"
)
TOKEN = re.compile(r"\((?:\\.|[^\\)])*\)|/[^\s/\[\]()]+|%itb-picture \S+|[^\s()/\[\]]+")
PDF_STRING_ESCAPES = {"n": "\n", "r": "\r", "t": "\t", "b": "\b", "f": "\f", "(": "(", ")": ")", "\\": "\\"}

type Matrix = tuple[float, float, float, float, float, float]
IDENTITY: Matrix = (1.0, 0.0, 0.0, 1.0, 0.0, 0.0)


def multiply(first: Matrix, second: Matrix) -> Matrix:
    """first x second, PDF row-vector order: `first cm` on a page whose matrix is `second`."""
    a, b, c, d, e, f = first
    a2, b2, c2, d2, e2, f2 = second
    return (
        a * a2 + b * c2,
        a * b2 + b * d2,
        c * a2 + d * c2,
        c * b2 + d * d2,
        e * a2 + f * c2 + e2,
        e * b2 + f * d2 + f2,
    )


def number(value: float) -> str:
    """A coordinate or size, to 0.01 point (never "-0.00")."""
    text = f"{value:.2f}"
    return "0.00" if text == "-0.00" else text


def colour(rgb: tuple[float, float, float]) -> str:
    """A colour, to 0.001 per channel."""
    return " ".join(f"{channel:.3f}" for channel in rgb)


def record_digest(records: list[str]) -> str:
    """sha256 prefix of a page's records, one per line."""
    return hashlib.sha256("".join(record + "\n" for record in records).encode("utf-8")).hexdigest()[:DIGEST_HEX_DIGITS]


def unescaped(literal: str) -> str:
    """The text of a PDF string literal "(...)"."""
    return re.sub(r"\\(.)", lambda match: PDF_STRING_ESCAPES.get(match.group(1), match.group(1)), literal[1:-1])


@dataclass
class GraphicsState:
    """What `q` saves: the page matrix, the colours, the line width and the text state."""

    matrix: Matrix = IDENTITY
    fill: tuple[float, float, float] = (0.0, 0.0, 0.0)
    stroke: tuple[float, float, float] = (0.0, 0.0, 0.0)
    line_width: float = 1.0
    font: str = ""
    font_size: float = 0.0
    leading: float = 0.0
    word_space: float = 0.0


@dataclass
class PageReader:
    """Reads the page code reportlab writes and turns what it draws into records."""

    font_names: dict[str, str]  # "/F1" -> "Helvetica"
    state: GraphicsState = field(default_factory=GraphicsState)
    saved: list[GraphicsState] = field(default_factory=list)
    text_matrix: Matrix = IDENTITY
    line_matrix: Matrix = IDENTITY
    operands: list[str] = field(default_factory=list)
    path_start: tuple[float, float] = (0.0, 0.0)
    segments: list[tuple[float, float, float, float]] = field(default_factory=list)
    rectangles: list[tuple[float, float, float, float]] = field(default_factory=list)
    picture: str = ""
    records: list[str] = field(default_factory=list)

    def numbers(self) -> list[float]:
        """The pending operands as numbers."""
        return [float(operand) for operand in self.operands]

    def point(self, x: float, y: float) -> tuple[float, float]:
        """A point of the drawing on the page."""
        a, b, c, d, e, f = self.state.matrix
        return a * x + c * y + e, b * x + d * y + f

    def move_text_line(self, dx: float, dy: float) -> None:
        """`Td`: the next text line, moved from the start of this one."""
        self.line_matrix = multiply((1.0, 0.0, 0.0, 1.0, dx, dy), self.line_matrix)
        self.text_matrix = self.line_matrix

    def show_text(self, text: str) -> None:
        """`Tj`: a text record, then the text position moves past the text."""
        state = self.state
        if text:
            _, _, _, _, x, y = multiply(self.text_matrix, state.matrix)
            self.records.append(
                f"T {number(x)} {number(y)} {self.font_names[state.font]} {state.font_size:g} "
                f"{colour(state.fill)} {state.word_space:.3f} {text}"
            )
        advance = stringWidth(text, self.font_names[state.font], state.font_size) + state.word_space * text.count(" ")
        self.text_matrix = multiply((1.0, 0.0, 0.0, 1.0, advance, 0.0), self.text_matrix)

    def fill_rectangles(self) -> None:
        """`f`: a record per rectangle of the path."""
        for x, y, width, height in self.rectangles:
            left, bottom = self.point(min(x, x + width), min(y, y + height))
            right, top = self.point(max(x, x + width), max(y, y + height))
            self.records.append(
                f"R {number(left)} {number(bottom)} {number(right - left)} {number(top - bottom)} "
                f"{colour(self.state.fill)}"
            )
        self.rectangles = []

    def stroke_segments(self) -> None:
        """`S`: a record per line of the path."""
        for x1, y1, x2, y2 in self.segments:
            start, end = self.point(x1, y1), self.point(x2, y2)
            self.records.append(
                f"L {number(start[0])} {number(start[1])} {number(end[0])} {number(end[1])} "
                f"{number(self.state.line_width)} {colour(self.state.stroke)}"
            )
        self.segments = []

    def draw_picture(self) -> None:
        """`Do`: a record of the marked picture in the box of the page matrix."""
        a, _, _, d, e, f = self.state.matrix
        self.records.append(f"P {number(e)} {number(f)} {number(a)} {number(d)} {self.picture}")

    def run(self, operator: str) -> None:  # noqa: C901, PLR0912 - one branch per PDF operator
        """Runs one operator on the pending operands."""
        values = self.operands
        if operator == "q":
            self.saved.append(self.state)
            self.state = replace(self.state)
        elif operator == "Q":
            self.state = self.saved.pop()
        elif operator == "cm":
            self.state.matrix = multiply(tuple(self.numbers()), self.state.matrix)  # type: ignore[arg-type]
        elif operator == "rg":
            self.state.fill = tuple(self.numbers())  # type: ignore[assignment]
        elif operator == "RG":
            self.state.stroke = tuple(self.numbers())  # type: ignore[assignment]
        elif operator == "w":
            self.state.line_width = self.numbers()[0]
        elif operator == "BT":
            self.text_matrix = self.line_matrix = IDENTITY
        elif operator == "Tm":
            self.text_matrix = self.line_matrix = tuple(self.numbers())  # type: ignore[assignment]
        elif operator == "Td":
            self.move_text_line(*self.numbers())
        elif operator == "T*":
            self.move_text_line(0.0, -self.state.leading)
        elif operator == "TL":
            self.state.leading = self.numbers()[0]
        elif operator == "Tf":
            self.state.font, self.state.font_size = values[0], float(values[1])
        elif operator == "Tw":
            self.state.word_space = self.numbers()[0]
        elif operator == "Tj":
            self.show_text(unescaped(values[0]))
        elif operator == "m":
            self.path_start = (self.numbers()[0], self.numbers()[1])
        elif operator == "l":
            end_x, end_y = self.numbers()
            self.segments.append((*self.path_start, end_x, end_y))
        elif operator == "re":
            self.rectangles.append(tuple(self.numbers()))  # type: ignore[arg-type]
        elif operator in ("f", "f*"):
            self.fill_rectangles()
        elif operator == "S":
            self.stroke_segments()
        elif operator == "Do":
            self.draw_picture()
        self.operands = []

    def read(self, code: list[str]) -> list[str]:
        """The records of one page's code."""
        for token in TOKEN.findall("\n".join(code)):
            if token.startswith(PICTURE_MARK):
                self.picture = token[len(PICTURE_MARK) :]
            elif token[0] in "(/" or token[0].isdigit() or token[0] in "-.":
                self.operands.append(token)
            else:
                self.run(token)
        return self.records


def full_precision(*values: object) -> str:
    """reportlab's `fp_str` without its rounding: every number as Python writes it."""
    numbers = values[0] if len(values) == 1 and isinstance(values[0], (list, tuple)) else values
    return " ".join(repr(float(str(value))) for value in numbers)


@contextlib.contextmanager
def _recorded_pages(folder: Path, pages: list[list[str]]) -> Iterator[None]:
    """While active, reportlab writes its numbers at full precision, marks every picture with its file, and each
    finished page adds its records to `pages`."""
    real_show_page = canvas.Canvas.showPage
    real_draw_image = canvas.Canvas.drawImage

    def recording_show_page(self: canvas.Canvas) -> None:
        font_names = {internal: name for name, internal in self._doc.fontMapping.items()}
        pages.append(PageReader(font_names).read(self._code))
        real_show_page(self)

    def marking_draw_image(self: canvas.Canvas, image: object, *arguments: object, **options: object) -> object:
        file_name = getattr(image, "fileName", image)  # an ImageReader or a file name
        self._code.append(PICTURE_MARK + Path(str(file_name)).relative_to(folder).as_posix())
        return real_draw_image(self, image, *arguments, **options)

    patches: list[tuple[Any, str, Any]] = [
        (canvas.Canvas, "showPage", recording_show_page),
        (canvas.Canvas, "drawImage", marking_draw_image),
        *(
            (module, "fp_str", full_precision)
            for module in (canvas, textobject, pathobject, pdfimages, tables, flowables)
        ),
    ]
    originals = [(owner, name, getattr(owner, name)) for owner, name, _ in patches]
    for owner, name, replacement in patches:
        setattr(owner, name, replacement)
    try:
        yield
    finally:
        for owner, name, original in originals:
            setattr(owner, name, original)


def page_records(case: str, *, with_stock: bool) -> list[list[str]]:
    """The records of every page of a golden case's instruction PDF."""
    model = model_from_json_text((PARITY_DATA_DIR / case / "build_model.model.json").read_text(encoding="utf-8"))
    pages: list[list[str]] = []
    with tempfile.TemporaryDirectory() as temporary, contextlib.redirect_stdout(io.StringIO()):
        folder = Path(temporary)
        stock = Stock.from_csv(str(STOCK_FILE)) if with_stock else None
        with _recorded_pages(folder, pages):
            outputs_handler.save_outputs(model, case, str(folder), stock, OutputOptions(make_pdf=True))
    return pages


def page_line(case: str, page_number: int, records: list[str]) -> str:
    """The fixture line of one page."""
    counts = [sum(1 for record in records if record.startswith(kind)) for kind in "TPRL"]
    return " ".join([case, str(page_number), *map(str, counts), record_digest(records)])


def fixture_text() -> str:
    """The text of the fixture file."""
    lines = [
        page_line(case, page_number, records)
        for case, with_stock in CASES
        for page_number, records in enumerate(page_records(case, with_stock=with_stock), start=1)
    ]
    return FILE_HEADER + "\n".join(lines) + "\n"


def main(argv: list[str]) -> int:
    """Write the fixture, or with --check say whether the committed file is up to date; the exit code."""
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="only report whether the committed file is up to date")
    arguments = parser.parse_args(argv)
    text = fixture_text()
    if arguments.check:
        up_to_date = PAGES_FILE.is_file() and PAGES_FILE.read_text(encoding="utf-8") == text
        print(f"{PAGES_FILE}: {'up to date' if up_to_date else 'STALE'}")
        return 0 if up_to_date else 1
    PAGES_FILE.parent.mkdir(parents=True, exist_ok=True)
    PAGES_FILE.write_text(text, encoding="utf-8", newline="\n")
    print(f"wrote {PAGES_FILE}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
