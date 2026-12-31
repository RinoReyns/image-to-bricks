"""cpp/tools/parity/side_by_side.py (Gate P7): the review pictures, the file comparisons and the command line, on
small synthetic pictures, CSV files and PDFs (the real run builds a golden case twice and is the user's)."""

import contextlib
import io
import os
import sys
import time
from pathlib import Path

import numpy as np
import support
from numpy.typing import NDArray
from PIL import Image
from reportlab.pdfgen import canvas

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity import side_by_side as gate
from parity.side_by_side_pictures import (
    DIFFERENCE_RGB,
    LABEL_HEIGHT_PIXELS,
    PANEL_GAP_PIXELS,
    ReviewEntry,
    compare_pixels,
    difference_picture,
    index_page_text,
    join_side_by_side,
    side_by_side_picture,
)

PICTURE_SIDE_PIXELS = 8
GREY = 128


def _grey_picture(width: int = PICTURE_SIDE_PIXELS, height: int = PICTURE_SIDE_PIXELS) -> NDArray[np.uint8]:
    return np.full((height, width, 3), GREY, dtype=np.uint8)


def _temp_dir(prefix: str) -> Path:
    return Path(support.make_temp_dir(prefix))


def test_two_changed_pixels_are_counted_and_lower_the_ssim() -> None:
    python_rgb = _grey_picture()
    cpp_rgb = python_rgb.copy()
    cpp_rgb[1, 2] = (0, 0, 0)
    cpp_rgb[5, 6, 2] = 0
    comparison = compare_pixels(python_rgb, cpp_rgb)
    assert (comparison.differing_pixels, comparison.total_pixels) == (2, PICTURE_SIDE_PIXELS**2)
    assert comparison.ssim is not None
    assert comparison.ssim < 1.0


def test_a_picture_smaller_than_the_ssim_window_gets_no_ssim() -> None:
    comparison = compare_pixels(_grey_picture(3, 3), _grey_picture(3, 3))
    assert comparison.ssim is None
    assert "SSIM n/a" in comparison.describe()


def test_the_difference_panel_shows_differing_pixels_in_red_and_the_rest_faded() -> None:
    mask = np.zeros((PICTURE_SIDE_PIXELS, PICTURE_SIDE_PIXELS), dtype=bool)
    mask[3, 4] = True
    panel = difference_picture(_grey_picture(), mask)
    assert tuple(panel[3, 4]) == tuple(DIFFERENCE_RGB)
    assert GREY < panel[0, 0, 0] < 255


def test_panels_are_joined_in_one_row_under_their_labels() -> None:
    panels = [Image.new("RGB", (10, 5)), Image.new("RGB", (20, 7))]
    joined = join_side_by_side(panels)
    assert joined.size == (10 + PANEL_GAP_PIXELS + 20, LABEL_HEIGHT_PIXELS + 7)


def test_pictures_of_one_size_get_three_panels_and_a_pixel_comparison() -> None:
    picture = Image.fromarray(_grey_picture())
    side_by_side = side_by_side_picture(picture, picture)
    assert side_by_side.is_pixel_identical
    assert side_by_side.picture.width == 3 * PICTURE_SIDE_PIXELS + 2 * PANEL_GAP_PIXELS


def test_pictures_of_different_sizes_get_two_panels_and_name_both_sizes() -> None:
    side_by_side = side_by_side_picture(Image.fromarray(_grey_picture()), Image.fromarray(_grey_picture(9, 8)))
    assert not side_by_side.has_same_size
    assert side_by_side.comparison is None
    assert side_by_side.describe() == "SIZE DIFFERS: Python (8, 8), C++ (9, 8)"
    assert side_by_side.picture.width == 2 * PICTURE_SIDE_PIXELS + 1 + PANEL_GAP_PIXELS


def test_the_index_page_escapes_names_and_links_every_picture() -> None:
    page = index_page_text("Gate <P7>", ["a & b"], [ReviewEntry("x<y>", "0 of 4", "review/x.png")])
    assert "Gate &lt;P7&gt;" in page
    assert "a &amp; b" in page
    assert 'src="review/x.png"' in page
    assert "x&lt;y&gt;" in page


def test_the_python_arguments_start_with_the_model_and_fill_the_placeholders() -> None:
    case = {"model": "bear.glb", "arguments": ["--stock", "{fixtures}/stock.csv", "--outdir", "{outdir}"]}
    arguments = gate.python_cli_arguments(case, Path("out"))
    assert arguments == [
        str(gate.PUBLIC_FIXTURES_DIR / "bear.glb"),
        "--stock",
        f"{gate.PUBLIC_FIXTURES_DIR}/stock.csv",
        "--outdir",
        "out",
    ]


def test_every_golden_case_of_the_gate_is_found_and_an_unknown_one_stops() -> None:
    for case_name in ("robot", "frog", "bear"):
        assert gate.read_golden_case(case_name)["name"] == case_name
    try:
        gate.read_golden_case("no such case")
    except SystemExit as stop:
        assert "bear" in str(stop)
    else:
        raise AssertionError("an unknown case must stop the run")


def test_only_the_pictures_of_p7_are_compared() -> None:
    assert gate.is_p7_picture("layers/layer_001.png")
    assert gate.is_p7_picture("layers/subassemblies/S1_step_01.png")
    assert gate.is_p7_picture("bear_view_front.png")
    assert not gate.is_p7_picture("bear_dbg1_raw_rgb.png")


def test_review_pictures_go_into_one_flat_folder() -> None:
    folder = Path("review")
    assert (
        gate.review_picture_path(folder, "layers/cumulative/step_001.png")
        == folder / "layers__cumulative__step_001.png"
    )
    assert (
        gate.review_picture_path(folder, "bear_instructions.pdf page 001")
        == folder / "bear_instructions.pdf_page_001.png"
    )


def test_csv_files_are_compared_byte_for_byte_and_missing_ones_are_named() -> None:
    root = _temp_dir("side_by_side_csv")
    python_dir, cpp_dir = root / "python", root / "cpp"
    for folder in (python_dir, cpp_dir):
        folder.mkdir()
        (folder / "bear_inventory.csv").write_bytes(b"a,b\r\n")
    (python_dir / "bear_buy_list.csv").write_bytes(b"x\r\n")
    (cpp_dir / "bear_stock_report.csv").write_bytes(b"x\n")
    (cpp_dir / "bear_stability.csv").write_bytes(b"not compared\n")
    report = gate.GateReport()
    with support.quiet_stdout():
        gate.compare_csv_files(report, python_dir, cpp_dir)
    assert report.lines == [
        "DIFFERS: CSV bear_buy_list.csv: only Python wrote it",
        "DIFFERS: CSV bear_stock_report.csv: only C++ wrote it",
        "CSV bear_inventory.csv: identical",
    ]
    (cpp_dir / "bear_inventory.csv").write_bytes(b"a,b\n")
    report = gate.GateReport()
    with support.quiet_stdout():
        gate.compare_csv_files(report, python_dir, cpp_dir)
    assert "DIFFERS: CSV bear_inventory.csv: the bytes differ" in report.lines


def test_the_newest_program_of_any_preset_is_run_and_a_missing_one_stops() -> None:
    build_dir = _temp_dir("side_by_side_build")
    older = build_dir / "linux-gcc" / "apps" / "itb" / gate.CPP_PROGRAM_STEM
    newer = build_dir / "windows-msvc" / "apps" / "itb" / "Release" / f"{gate.CPP_PROGRAM_STEM}.exe"
    for program in (older, newer):
        program.parent.mkdir(parents=True)
        program.write_bytes(b"")
    (older.parent / f"{gate.CPP_PROGRAM_STEM}.pdb").write_bytes(b"")
    now = time.time()
    os.utime(older, (now - 60, now - 60))
    os.utime(newer, (now, now))
    assert gate.find_cpp_program(build_dir) == newer
    try:
        gate.find_cpp_program(_temp_dir("side_by_side_empty"))
    except SystemExit as stop:
        assert gate.CPP_PROGRAM_STEM in str(stop)
    else:
        raise AssertionError("a missing program must stop the run")


def test_an_existing_output_folder_is_refused() -> None:
    existing = _temp_dir("side_by_side_outdir")
    with contextlib.redirect_stderr(io.StringIO()):
        try:
            gate.parse_arguments(["bear", "--outdir", str(existing)])
        except SystemExit as stop:
            assert stop.code != 0
        else:
            raise AssertionError("an existing --outdir must be refused")


def test_every_page_of_a_pdf_is_rendered_with_its_text_and_the_file_is_closed() -> None:
    pdf_path = _temp_dir("side_by_side_pdf") / "two_pages.pdf"
    document = canvas.Canvas(str(pdf_path), pagesize=(100, 50))
    for text in ("first", "second"):
        document.drawString(10, 20, text)
        document.showPage()
    document.save()
    pictures, texts = gate.render_pdf_pages(pdf_path)
    assert [picture.size for picture in pictures] == [(150, 75), (150, 75)]
    assert [text.strip() for text in texts] == ["first", "second"]
    pdf_path.unlink()


if __name__ == "__main__":
    support.run_tests(globals())
