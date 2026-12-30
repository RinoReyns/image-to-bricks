"""The pictures of the Gate P7 review (side_by_side.py): one picture per compared pair, Python on the left, C++ in the
middle and their differing pixels on the right, and the index page that lists them.

The difference panel shows the Python picture faded to light grey with every differing pixel in red, so a few
pixels of a corner stand out as well as a missing piece."""

import html
from dataclasses import dataclass
from pathlib import Path

import numpy as np
from numpy.typing import NDArray
from PIL import Image, ImageDraw, ImageFont
from skimage.metrics import structural_similarity

FONT_FILE = Path(__file__).resolve().parents[3] / "assets" / "fonts" / "DejaVuSans.ttf"
LABEL_FONT_SIZE = 16
LABEL_HEIGHT_PIXELS = 24
PANEL_GAP_PIXELS = 12
BACKGROUND_RGB = (255, 255, 255)
LABEL_RGB = (0, 0, 0)
DIFFERENCE_RGB = np.array([220, 0, 0], dtype=np.uint8)
FADED_SHARE = 0.25  # how much of the Python picture shows under the red pixels: enough to see where they are
SSIM_MIN_SIDE_PIXELS = 7  # skimage's default window; smaller pictures get no SSIM
PANEL_LABELS = ("Python", "C++", "differing pixels")
INDEX_FILE_NAME = "index.html"


@dataclass(frozen=True)
class PixelComparison:
    """How two pictures of the same size differ: differing pixels and the SSIM (None for a tiny picture)."""

    differing_pixels: int
    total_pixels: int
    ssim: float | None

    def describe(self) -> str:
        """One line: differing pixels, their share and the SSIM."""
        share = 100.0 * self.differing_pixels / self.total_pixels if self.total_pixels else 0.0
        ssim_text = "n/a" if self.ssim is None else f"{self.ssim:.4f}"
        return f"{self.differing_pixels} of {self.total_pixels} pixels differ ({share:.2f} %), SSIM {ssim_text}"


@dataclass(frozen=True)
class ReviewEntry:
    """One picture of the index page: its title, the line under it and the file, relative to the index."""

    title: str
    description: str
    picture_path: str


def differing_pixel_mask(python_rgb: NDArray[np.uint8], cpp_rgb: NDArray[np.uint8]) -> NDArray[np.bool_]:
    """[row, column] True where any channel differs; both pictures [row, column, 3] of one size."""
    mask: NDArray[np.bool_] = np.any(python_rgb != cpp_rgb, axis=2)
    return mask


def compare_pixels(python_rgb: NDArray[np.uint8], cpp_rgb: NDArray[np.uint8]) -> PixelComparison:
    """Differing pixels and SSIM of two RGB pictures of one size."""
    mask = differing_pixel_mask(python_rgb, cpp_rgb)
    ssim = None
    if min(python_rgb.shape[:2]) >= SSIM_MIN_SIDE_PIXELS:
        ssim = float(structural_similarity(python_rgb, cpp_rgb, channel_axis=2, data_range=255))
    return PixelComparison(int(mask.sum()), int(mask.size), ssim)


def difference_picture(python_rgb: NDArray[np.uint8], mask: NDArray[np.bool_]) -> NDArray[np.uint8]:
    """The Python picture faded toward white, with the pixels of `mask` in red."""
    white = np.full_like(python_rgb, 255)
    faded = (FADED_SHARE * python_rgb + (1.0 - FADED_SHARE) * white).astype(np.uint8)
    faded[mask] = DIFFERENCE_RGB
    return faded


def _label_font() -> ImageFont.FreeTypeFont:
    return ImageFont.truetype(str(FONT_FILE), LABEL_FONT_SIZE)


def join_side_by_side(panels: list[Image.Image]) -> Image.Image:
    """The panels in one row, tops aligned, each under its label of PANEL_LABELS."""
    width = sum(panel.width for panel in panels) + PANEL_GAP_PIXELS * (len(panels) - 1)
    height = LABEL_HEIGHT_PIXELS + max(panel.height for panel in panels)
    joined = Image.new("RGB", (width, height), BACKGROUND_RGB)
    draw = ImageDraw.Draw(joined)
    font = _label_font()
    left = 0
    for label, panel in zip(PANEL_LABELS, panels, strict=False):
        draw.text((left, 0), label, fill=LABEL_RGB, font=font)
        joined.paste(panel, (left, LABEL_HEIGHT_PIXELS))
        left += panel.width + PANEL_GAP_PIXELS
    return joined


@dataclass(frozen=True)
class SideBySide:
    """The review picture of a pair and how the pair differs (`comparison` is None when the sizes differ)."""

    picture: Image.Image
    python_size: tuple[int, int]
    cpp_size: tuple[int, int]
    comparison: PixelComparison | None

    @property
    def has_same_size(self) -> bool:
        """Whether both pictures have the same width and height."""
        return self.python_size == self.cpp_size

    @property
    def is_pixel_identical(self) -> bool:
        """Whether both pictures have the same size and every pixel."""
        return self.comparison is not None and self.comparison.differing_pixels == 0

    def describe(self) -> str:
        """One line: the pixel comparison, or the two sizes when they differ."""
        if self.comparison is None:
            return f"SIZE DIFFERS: Python {self.python_size}, C++ {self.cpp_size}"
        return self.comparison.describe()


def side_by_side_picture(python_picture: Image.Image, cpp_picture: Image.Image) -> SideBySide:
    """The review picture of a pair: three panels for pictures of one size, Python and C++ only otherwise."""
    python_rgb = np.asarray(python_picture.convert("RGB"))
    cpp_rgb = np.asarray(cpp_picture.convert("RGB"))
    panels = [Image.fromarray(python_rgb), Image.fromarray(cpp_rgb)]
    comparison = None
    if python_rgb.shape == cpp_rgb.shape:
        mask = differing_pixel_mask(python_rgb, cpp_rgb)
        panels.append(Image.fromarray(difference_picture(python_rgb, mask)))
        comparison = compare_pixels(python_rgb, cpp_rgb)
    return SideBySide(join_side_by_side(panels), python_picture.size, cpp_picture.size, comparison)


def index_page_text(title: str, summary_lines: list[str], entries: list[ReviewEntry]) -> str:
    """The HTML of the index page: the summary, then every review picture under its title and line."""
    sections = [
        f'<h2 id="entry{number}">{html.escape(entry.title)}</h2>\n<p>{html.escape(entry.description)}</p>\n'
        f'<img loading="lazy" src="{html.escape(entry.picture_path)}" alt="{html.escape(entry.title)}">'
        for number, entry in enumerate(entries, start=1)
    ]
    summary = html.escape("\n".join(summary_lines))
    return (
        f'<!DOCTYPE html>\n<html lang="en">\n<head>\n<meta charset="utf-8">\n<title>{html.escape(title)}</title>\n'
        "<style>body{font-family:sans-serif;margin:16px} img{max-width:100%;border:1px solid #ccc}</style>\n"
        f"</head>\n<body>\n<h1>{html.escape(title)}</h1>\n<pre>{summary}</pre>\n"
        + "\n".join(sections)
        + "\n</body>\n</html>\n"
    )


def write_index_page(folder: Path, title: str, summary_lines: list[str], entries: list[ReviewEntry]) -> Path:
    """Writes index.html into `folder`; returns its path."""
    path = folder / INDEX_FILE_NAME
    path.write_text(index_page_text(title, summary_lines, entries), encoding="utf-8")
    return path
