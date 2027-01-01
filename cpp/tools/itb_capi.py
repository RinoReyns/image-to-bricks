"""Python access to the C++ build through the C interface (cpp/include/itb/capi/itb_capi.h): the shared library that
CMake builds on the desktop is loaded with ctypes, so Python needs no second implementation of the build.

    from itb_capi import load_library, build
    report = build(load_library(find_library(build_folder)), "robot.glb", {"target-studs": 12}, "out")
"""

import ctypes
import json
import sys
from pathlib import Path
from typing import Any

LIBRARY_BASE_NAME = "itb_capi"
WINDOWS_PLATFORM = "win32"
MACOS_PLATFORM = "darwin"


class CApiError(RuntimeError):
    """The message of `itb_last_error()`: the build was refused or failed."""


def library_file_name() -> str:
    """The file name CMake gives the shared library on this platform."""
    if sys.platform == WINDOWS_PLATFORM:
        return f"{LIBRARY_BASE_NAME}.dll"
    if sys.platform == MACOS_PLATFORM:
        return f"lib{LIBRARY_BASE_NAME}.dylib"
    return f"lib{LIBRARY_BASE_NAME}.so"


def find_library(build_folder: Path) -> Path | None:
    """The shared library below a CMake build folder, or None when it is not built."""
    found = sorted(build_folder.rglob(library_file_name()))
    return found[0] if found else None


def load_library(path: Path) -> ctypes.CDLL:
    """Loads the shared library and declares the types of its functions."""
    library = ctypes.CDLL(str(path))
    library.itb_build.argtypes = [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_char_p]
    library.itb_build.restype = ctypes.c_char_p
    library.itb_last_error.argtypes = []
    library.itb_last_error.restype = ctypes.c_char_p
    return library


def build(library: ctypes.CDLL, glb_path: Path | str, options: dict[str, Any], outdir: Path | str) -> dict[str, Any]:
    """Builds a model like the command line `itb`, with the options of the command line as a dict.

    Returns the report: {"pieces", "layers", "files", "warnings"}. Raises CApiError with the command line's message.
    """
    result = library.itb_build(str(glb_path).encode(), json.dumps(options).encode(), str(outdir).encode())
    if result is None:
        raise CApiError(library.itb_last_error().decode())
    report: dict[str, Any] = json.loads(result.decode())
    return report
