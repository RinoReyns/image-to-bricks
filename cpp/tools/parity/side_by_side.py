"""Gate P7 (docs/cpp_port/PLAN.md): the outputs of one golden build made by Python and by C++, side by side.

Runs model_to_bricks.py with the golden case's arguments (tests/fixtures/public/golden_cases.json) and the C++
program itb_golden_outputs (cpp/tests/gate) on the same case, then compares what P7 ported:

- the CSV files (inventory, owned layers, stock report, buy list): byte for byte (E0);
- the pictures (layer maps, sub-assembly pictures, isometric, step and flat views): the same files in the same sizes
  (E2), with the differing pixels and the SSIM for information;
- the instruction PDF: the same page count and the same text on every page (E2), every page rendered with PDFium for
  both files and compared like a picture.

Everything goes to a new folder: python/ and cpp/ hold the two builds, review/ one picture per pair (Python left,
C++ middle, differing pixels right) and index.html lists them, PDF pages first. Nothing is committed (FX2).

    python cpp/tools/parity/side_by_side.py bear --outdir gate_p7_bear_1

Exit code 0 when everything compared at E0 / E2 is equal, 1 otherwise (each difference is in summary.txt and printed).
"""

import argparse
import json
import subprocess
import sys
import time
from collections.abc import Sequence
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))  # cpp/tools, for the package parity

import pypdfium2 as pdfium
from parity.side_by_side_pictures import ReviewEntry, SideBySide, side_by_side_picture, write_index_page
from PIL import Image

PROJECT_DIR = Path(__file__).resolve().parents[3]
CLI_SCRIPT = PROJECT_DIR / "model_to_bricks.py"
PUBLIC_FIXTURES_DIR = PROJECT_DIR / "tests" / "fixtures" / "public"
GOLDEN_CASES_FILE = PUBLIC_FIXTURES_DIR / "golden_cases.json"
CPP_BUILD_DIR = PROJECT_DIR / "cpp" / "build"
CPP_PROGRAM_STEM = "itb_golden_outputs"
CSV_SUFFIXES = ("_inventory.csv", "_owned_layers.csv", "_stock_report.csv", "_buy_list.csv")
FLAT_VIEW_MARKER = "_view_"
LAYERS_FOLDER = "layers"
PDF_SUFFIX = "_instructions.pdf"
PDF_RENDER_SCALE = 1.5  # PDFium pixels per PDF point: 108 dpi, enough to read the parts tables
PYTHON_FOLDER = "python"
CPP_FOLDER = "cpp"
REVIEW_FOLDER = "review"
SUMMARY_FILE_NAME = "summary.txt"
EXIT_EQUAL = 0
EXIT_DIFFERENT = 1


@dataclass
class GateReport:
    """What the comparison found: summary lines, the review pictures and whether anything at E0 / E2 differs."""

    lines: list[str] = field(default_factory=list)
    entries: list[ReviewEntry] = field(default_factory=list)
    has_difference: bool = False

    def add_line(self, line: str) -> None:
        """Adds an information line and prints it."""
        self.lines.append(line)
        print(line)

    def add_difference(self, line: str) -> None:
        """Adds a line about a difference at E0 / E2 and prints it."""
        self.has_difference = True
        self.add_line(f"DIFFERS: {line}")


def read_golden_case(case_name: str) -> dict[str, Any]:
    """The entry of golden_cases.json named `case_name`; SystemExit when there is none."""
    cases = json.loads(GOLDEN_CASES_FILE.read_text(encoding="utf-8"))["cases"]
    for case in cases:
        if case["name"] == case_name:
            found: dict[str, Any] = case
            return found
    names = ", ".join(case["name"] for case in cases)
    raise SystemExit(f"no golden case {case_name!r} in {GOLDEN_CASES_FILE} (cases: {names})")


def python_cli_arguments(case: dict[str, Any], outdir: Path) -> list[str]:
    """model_to_bricks.py's arguments of a golden case: the model first, {fixtures} and {outdir} filled in."""
    filled = [
        argument.replace("{fixtures}", str(PUBLIC_FIXTURES_DIR)).replace("{outdir}", str(outdir))
        for argument in case["arguments"]
    ]
    return [str(PUBLIC_FIXTURES_DIR / case["model"]), *filled]


def find_cpp_program(build_dir: Path) -> Path:
    """The newest itb_golden_outputs under <build_dir>/<preset>/tools (any configuration); SystemExit if none."""
    programs = [
        path
        for path in build_dir.glob(f"*/tools/**/{CPP_PROGRAM_STEM}*")
        if path.is_file() and path.stem == CPP_PROGRAM_STEM and path.suffix in {"", ".exe"}
    ]
    if not programs:
        raise SystemExit(f"{CPP_PROGRAM_STEM} not found under {build_dir}: build a preset first (README of cpp/)")
    return max(programs, key=lambda path: path.stat().st_mtime)


def run_timed(command: Sequence[str], log_path: Path) -> float:
    """Runs a command with its output in `log_path`; returns the wall time in seconds. SystemExit when it fails."""
    started = time.perf_counter()
    with log_path.open("w", encoding="utf-8") as log:
        process = subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, check=False, cwd=PROJECT_DIR)
    seconds = time.perf_counter() - started
    if process.returncode != 0:
        raise SystemExit(f"{command[0]} failed with exit code {process.returncode}, see {log_path}")
    return seconds


def is_p7_picture(relative_path: str) -> bool:
    """Whether a PNG file is one of P7's pictures: under layers/, or a flat view (not the --debug colour pictures)."""
    return relative_path.startswith(f"{LAYERS_FOLDER}/") or FLAT_VIEW_MARKER in relative_path


def files_ending_with(folder: Path, suffixes: tuple[str, ...]) -> set[str]:
    """Paths relative to `folder` (with '/') of the files whose names end with one of `suffixes`."""
    return {
        path.relative_to(folder).as_posix()
        for path in folder.rglob("*")
        if path.is_file() and path.name.endswith(suffixes)
    }


def report_missing(report: GateReport, kind: str, python_files: set[str], cpp_files: set[str]) -> list[str]:
    """Reports the files only one side wrote; returns the paths both wrote, sorted."""
    for path in sorted(python_files - cpp_files):
        report.add_difference(f"{kind} {path}: only Python wrote it")
    for path in sorted(cpp_files - python_files):
        report.add_difference(f"{kind} {path}: only C++ wrote it")
    return sorted(python_files & cpp_files)


def compare_csv_files(report: GateReport, python_dir: Path, cpp_dir: Path) -> None:
    """E0: every CSV file byte for byte."""
    shared = report_missing(
        report, "CSV", files_ending_with(python_dir, CSV_SUFFIXES), files_ending_with(cpp_dir, CSV_SUFFIXES)
    )
    for path in shared:
        if (python_dir / path).read_bytes() == (cpp_dir / path).read_bytes():
            report.add_line(f"CSV {path}: identical")
        else:
            report.add_difference(f"CSV {path}: the bytes differ")


def review_picture_path(review_dir: Path, name: str) -> Path:
    """Where the review picture of `name` (a relative picture path or a page name) goes: one flat folder, so
    "layers/layer_001.png" becomes "layers__layer_001.png" and "x.pdf page 001" becomes "x.pdf_page_001.png"."""
    return review_dir / (name.removesuffix(".png").replace("/", "__").replace(" ", "_") + ".png")


def add_review_picture(
    report: GateReport, review_dir: Path, name: str, pair: tuple[Image.Image, Image.Image]
) -> SideBySide:
    """Writes the review picture of a pair and adds it to the index; returns the comparison."""
    side_by_side = side_by_side_picture(*pair)
    path = review_picture_path(review_dir, name)
    side_by_side.picture.save(path)
    report.entries.append(ReviewEntry(name, side_by_side.describe(), path.relative_to(review_dir.parent).as_posix()))
    return side_by_side


def compare_pictures(report: GateReport, python_dir: Path, cpp_dir: Path, review_dir: Path) -> None:
    """E2: the same picture files in the same sizes; the pixels for information."""
    python_pictures = {path for path in files_ending_with(python_dir, (".png",)) if is_p7_picture(path)}
    cpp_pictures = {path for path in files_ending_with(cpp_dir, (".png",)) if is_p7_picture(path)}
    shared = report_missing(report, "picture", python_pictures, cpp_pictures)
    identical_count = 0
    for path in shared:
        with Image.open(python_dir / path) as python_picture, Image.open(cpp_dir / path) as cpp_picture:
            side_by_side = add_review_picture(report, review_dir, path, (python_picture, cpp_picture))
        if not side_by_side.has_same_size:
            report.add_difference(f"picture {path}: {side_by_side.describe()}")
        identical_count += side_by_side.is_pixel_identical
    report.add_line(f"pictures: {len(shared)} in both, {identical_count} identical to the pixel")


def render_pdf_pages(pdf_path: Path) -> tuple[list[Image.Image], list[str]]:
    """Every page of a PDF rendered by PDFium, and its text; the file is closed again (Windows locks open files)."""
    document = pdfium.PdfDocument(str(pdf_path))
    try:
        pictures = [page.render(scale=PDF_RENDER_SCALE).to_pil() for page in document]
        texts = [page.get_textpage().get_text_range() for page in document]
    finally:
        document.close()
    return pictures, texts


def compare_pdf(report: GateReport, python_dir: Path, cpp_dir: Path, review_dir: Path) -> None:
    """E2: page count and every page's text; every page as a picture for the review."""
    shared = report_missing(
        report, "PDF", files_ending_with(python_dir, (PDF_SUFFIX,)), files_ending_with(cpp_dir, (PDF_SUFFIX,))
    )
    for path in shared:
        python_pages, python_texts = render_pdf_pages(python_dir / path)
        cpp_pages, cpp_texts = render_pdf_pages(cpp_dir / path)
        if len(python_pages) != len(cpp_pages):
            report.add_difference(f"PDF {path}: Python {len(python_pages)} pages, C++ {len(cpp_pages)}")
        page_count = min(len(python_pages), len(cpp_pages))
        for index in range(page_count):
            if python_texts[index] != cpp_texts[index]:
                report.add_difference(f"PDF {path} page {index + 1}: the text differs")
            pair = (python_pages[index], cpp_pages[index])
            add_review_picture(report, review_dir, f"{path} page {index + 1:03d}", pair)
        report.add_line(f"PDF {path}: {page_count} pages compared")


def run_gate(case_name: str, outdir: Path, cpp_program: Path) -> GateReport:
    """Both builds of one golden case into `outdir`, then every comparison; writes summary.txt and index.html."""
    python_dir, cpp_dir, review_dir = outdir / PYTHON_FOLDER, outdir / CPP_FOLDER, outdir / REVIEW_FOLDER
    review_dir.mkdir(parents=True)
    report = GateReport()
    case = read_golden_case(case_name)
    python_seconds = run_timed(
        [sys.executable, str(CLI_SCRIPT), *python_cli_arguments(case, python_dir)], outdir / "python_log.txt"
    )
    cpp_seconds = run_timed([str(cpp_program), case_name, str(cpp_dir)], outdir / "cpp_log.txt")
    report.add_line(f"{case_name}: Python {python_seconds:.1f} s, C++ {cpp_seconds:.1f} s ({cpp_program.name})")
    compare_csv_files(report, python_dir, cpp_dir)
    compare_pdf(report, python_dir, cpp_dir, review_dir)
    compare_pictures(report, python_dir, cpp_dir, review_dir)
    report.add_line("RESULT: " + ("differences, see above" if report.has_difference else "equal at E0 / E2"))
    (outdir / SUMMARY_FILE_NAME).write_text("\n".join(report.lines) + "\n", encoding="utf-8")
    title = f"Gate P7: {case_name}, Python left, C++ right"
    index_path = write_index_page(outdir, title, report.lines, report.entries)
    print(f"  -> {index_path}")
    return report


def parse_arguments(arguments: Sequence[str]) -> argparse.Namespace:
    """The command line; --outdir must be a new folder (Windows locks open pictures)."""
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("case", help="golden case of tests/fixtures/public/golden_cases.json, e.g. bear")
    parser.add_argument("--outdir", type=Path, required=True, help="new folder for both builds and the review")
    parser.add_argument("--cpp-program", type=Path, help=f"{CPP_PROGRAM_STEM} to run (default: newest under cpp/build)")
    parsed = parser.parse_args(arguments)
    if parsed.outdir.exists():
        parser.error(f"--outdir {parsed.outdir} exists: give a new folder")
    return parsed


def main(arguments: Sequence[str]) -> int:
    """Runs the gate for one case; returns the exit code."""
    parsed = parse_arguments(arguments)
    cpp_program = parsed.cpp_program or find_cpp_program(CPP_BUILD_DIR)
    report = run_gate(parsed.case, parsed.outdir.resolve(), cpp_program.resolve())
    return EXIT_DIFFERENT if report.has_difference else EXIT_EQUAL


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
