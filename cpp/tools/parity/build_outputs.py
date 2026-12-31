"""The files of a build compared between Python and itb (docs/cpp_port/PLAN.md, P8.2).

The levels are those of PLAN.md 4.2:
- pieces (E0): the fingerprint (tests/support.fingerprint_model) of Python's --save-model file and of itb's model file;
- CSV files (E0): every CSV file, byte for byte;
- pictures (E2): the same picture files (layer maps, sub-assembly pictures, isometric, step and flat views); their
  pixels are E2 and reviewed with side_by_side.py; the colour debug pictures and --debug's pictures are not ported;
- the instruction PDF (E2): the same page count and the same text on every page (PDFium).

Each comparison gives its differences as text lines, [] when equal.
"""

import pickle
from pathlib import Path

import pypdfium2 as pdfium
import support
from parity.model_json import model_from_json_text

PYTHON_MODEL_SUFFIX = "_model.pkl"
CPP_MODEL_SUFFIX = "_model.json"
CSV_SUFFIX = ".csv"
PICTURE_SUFFIX = ".png"
PDF_SUFFIX = "_instructions.pdf"
LAYERS_FOLDER = "layers"
FLAT_VIEW_MARKER = "_view_"


def relative_files(folder: Path, suffix: str) -> set[str]:
    """Paths relative to `folder` (with '/') of the files whose names end with `suffix`."""
    return {path.relative_to(folder).as_posix() for path in folder.rglob(f"*{suffix}") if path.is_file()}


def one_side_only(kind: str, python_files: set[str], cpp_files: set[str]) -> list[str]:
    """A line per file only one side wrote."""
    return [f"{kind} {path}: only Python wrote it" for path in sorted(python_files - cpp_files)] + [
        f"{kind} {path}: only C++ wrote it" for path in sorted(cpp_files - python_files)
    ]


def compare_pieces(python_dir: Path, cpp_dir: Path) -> list[str]:
    """The fingerprints of the two models; one line when they differ or a model file is missing."""
    python_models = sorted(python_dir.glob(f"*{PYTHON_MODEL_SUFFIX}"))
    cpp_models = sorted(cpp_dir.glob(f"*{CPP_MODEL_SUFFIX}"))
    if len(python_models) != 1 or len(cpp_models) != 1:
        return [f"pieces: expected one model file per side, found {len(python_models)} and {len(cpp_models)}"]
    with python_models[0].open("rb") as model_file:
        python_fingerprint = support.fingerprint_model(pickle.load(model_file))
    cpp_fingerprint = support.fingerprint_model(model_from_json_text(cpp_models[0].read_text(encoding="utf-8")))
    if python_fingerprint == cpp_fingerprint:
        return []
    return [f"pieces: fingerprint {python_fingerprint} (Python), {cpp_fingerprint} (C++)"]


def compare_csv_files(python_dir: Path, cpp_dir: Path) -> list[str]:
    """Every CSV file byte for byte; a line per file that differs or that one side did not write."""
    python_files, cpp_files = relative_files(python_dir, CSV_SUFFIX), relative_files(cpp_dir, CSV_SUFFIX)
    differences = one_side_only("CSV", python_files, cpp_files)
    for path in sorted(python_files & cpp_files):
        if (python_dir / path).read_bytes() != (cpp_dir / path).read_bytes():
            differences.append(f"CSV {path}: the bytes differ")
    return differences


def is_ported_picture(relative_path: str) -> bool:
    """Whether a picture is one itb draws: under layers/, or a flat view."""
    return relative_path.startswith(f"{LAYERS_FOLDER}/") or FLAT_VIEW_MARKER in relative_path


def compare_picture_files(python_dir: Path, cpp_dir: Path) -> list[str]:
    """A line per ported picture that only one side wrote."""
    python_files = {path for path in relative_files(python_dir, PICTURE_SUFFIX) if is_ported_picture(path)}
    return one_side_only("picture", python_files, relative_files(cpp_dir, PICTURE_SUFFIX))


def pdf_page_texts(pdf_path: Path) -> list[str]:
    """The text of every page; the file is closed again (Windows locks open files)."""
    document = pdfium.PdfDocument(str(pdf_path))
    try:
        return [page.get_textpage().get_text_range() for page in document]
    finally:
        document.close()


def compare_pdf_files(python_dir: Path, cpp_dir: Path) -> list[str]:
    """The page count and the text of every page of each instruction PDF."""
    python_files, cpp_files = relative_files(python_dir, PDF_SUFFIX), relative_files(cpp_dir, PDF_SUFFIX)
    differences = one_side_only("PDF", python_files, cpp_files)
    for path in sorted(python_files & cpp_files):
        python_texts, cpp_texts = pdf_page_texts(python_dir / path), pdf_page_texts(cpp_dir / path)
        if len(python_texts) != len(cpp_texts):
            differences.append(f"PDF {path}: Python {len(python_texts)} pages, C++ {len(cpp_texts)}")
        for page_number, (python_text, cpp_text) in enumerate(zip(python_texts, cpp_texts, strict=False), start=1):
            if python_text != cpp_text:
                differences.append(f"PDF {path} page {page_number}: the text differs")
    return differences
