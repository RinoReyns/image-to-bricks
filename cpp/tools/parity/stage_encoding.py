"""How the values of a pipeline stage are written as parity fixtures: scalars, lists and options as JSON, every numpy
array as raw little-endian bytes in a blob file that the JSON names together with its shape and dtype (the files of a
folder: fixture_pack.py).

Values become JSON like this: dataclasses and NamedTuples -> objects with their field names; tuples -> lists; sets ->
sorted lists; dicts -> {"pairs": [[key, value], ...]} in insertion order; slices -> {"slice": [start, stop, step]};
non-finite floats -> {"float": "inf"}; a mesh -> its vertices, faces and vertex colours; a Stock -> its ledgers; a
scipy k-d tree -> {"kd_tree_points": <number of points>} (its points are made from other inputs, which the C++ code
builds the tree from again).
"""

import dataclasses
import hashlib
import math
import os
from collections.abc import Mapping
from pathlib import Path
from typing import Any

import numpy as np
from numpy.typing import NDArray
from parity.fixture_pack import MAX_FIXTURE_FILE_BYTES, FixturePackWriter, read_pack
from scipy.spatial import cKDTree

from image_to_bricks.stock import Stock

MESH_ARRAYS = ("vertices", "faces")
STOCK_LEDGERS = ("have", "used", "specials", "l_have", "l_used")  # attributes of Stock that define its state


def read_stage_record(folder: Path, stage_name: str) -> dict[str, Any]:
    """The record of the case stage_name in the pack of folder, as FixtureEncoder.write_stage wrote it."""
    record: dict[str, Any] = read_pack(folder).record_by_case[stage_name]
    return record


def read_fixture_array(folder: Path, entry: Mapping[str, Any]) -> NDArray[Any]:
    """The array an encoded entry ({"array", "dtype", "shape"}) names, read from the pack of folder."""
    return read_pack(folder).read_array(entry)


def write_fixture_file(path: Path, content: bytes) -> None:
    """Write one fixture file; ValueError if it is too large to be committed."""
    if len(content) > MAX_FIXTURE_FILE_BYTES:
        raise ValueError(f"{path.name}: {len(content)} bytes, a fixture file may have at most {MAX_FIXTURE_FILE_BYTES}")
    path.write_bytes(content)


class FixtureEncoder:
    """Gives the arrays and stage records of one folder to its pack writer. An array with the same content as an
    earlier one is not stored again: the JSON names the earlier array."""

    def __init__(self, pack: FixturePackWriter, placeholder_by_folder: Mapping[str, str]) -> None:
        """placeholder_by_folder: folders of this computer that appear in strings -> the placeholder written instead,
        e.g. {"/tmp/build": "{outdir}"}; list inner folders before outer ones."""
        self.pack = pack
        self.placeholder_by_folder = dict(placeholder_by_folder)
        self._array_name_by_content: dict[tuple[str, tuple[int, ...], str], str] = {}

    def write_stage(self, stage_name: str, record: Mapping[str, object]) -> None:
        """The case stage_name from a record whose values are already encoded (see encode)."""
        self.pack.add_case(stage_name, record)

    def encode(self, value: object, array_path: str) -> object:
        """The JSON form of value; its arrays are stored as <array_path>[.<part>]. TypeError for a type that has no
        defined form."""
        if isinstance(value, np.generic):
            value = value.item()
        if value is None or isinstance(value, bool | int | float | str):
            return self._encode_scalar(value)
        if hasattr(value, "dtype") and hasattr(value, "shape"):
            return self._encode_array(np.asarray(value), array_path)
        if isinstance(value, slice):
            return {"slice": self.encode([value.start, value.stop, value.step], array_path)}
        if isinstance(value, cKDTree):
            return {"kd_tree_points": int(value.n)}
        return self._encode_container(value, array_path)

    def _encode_scalar(self, value: float | str | None) -> object:
        """encode for single values (bool and int included)."""
        if isinstance(value, str):
            return self._replace_folders(value)
        if isinstance(value, float) and not math.isfinite(value):
            return {"float": repr(value)}
        return value

    def _encode_container(self, value: object, array_path: str) -> object:
        """encode for values made of other values."""
        if dataclasses.is_dataclass(value) and not isinstance(value, type):
            names = [item.name for item in dataclasses.fields(value)]
            return self._encode_fields({name: getattr(value, name) for name in names}, array_path)
        if isinstance(value, tuple) and hasattr(value, "_asdict"):
            return self._encode_fields(value._asdict(), array_path)
        if isinstance(value, Stock):
            return self._encode_fields({name: getattr(value, name) for name in STOCK_LEDGERS}, array_path)
        if isinstance(value, Mapping):
            pairs = [self.encode(list(pair), f"{array_path}.{index}") for index, pair in enumerate(value.items())]
            return {"pairs": pairs}
        if isinstance(value, set | frozenset):
            value = sorted(value)
        if isinstance(value, list | tuple):
            return [self.encode(item, f"{array_path}.{index}") for index, item in enumerate(value)]
        if hasattr(value, "vertices") and hasattr(value, "faces"):
            return self._encode_mesh(value, array_path)
        raise TypeError(f"{array_path}: no fixture form for {type(value).__name__}")

    def _encode_fields(self, value_by_name: Mapping[str, object], array_path: str) -> dict[str, object]:
        return {name: self.encode(value, f"{array_path}.{name}") for name, value in value_by_name.items()}

    def _encode_mesh(self, mesh: object, array_path: str) -> dict[str, object]:
        """Vertices, faces and vertex colours (null without them) of a trimesh mesh."""
        parts = {name: getattr(mesh, name) for name in MESH_ARRAYS}
        parts["vertex_colours"] = getattr(getattr(mesh, "visual", None), "vertex_colors", None)
        arrays = {name: None if part is None else np.asarray(part) for name, part in parts.items()}
        return self._encode_fields(arrays, array_path)

    def _encode_array(self, array: NDArray[np.generic], array_path: str) -> dict[str, object]:
        if array.dtype.hasobject:
            raise TypeError(f"{array_path}: an object array has no raw form")
        little_endian = array.astype(array.dtype.newbyteorder("<"), copy=False)
        content = little_endian.tobytes(order="C")
        key = (array.dtype.name, array.shape, hashlib.sha256(content).hexdigest())
        array_name = self._array_name_by_content.get(key)
        if array_name is None:
            array_name = array_path
            self.pack.add_array(array_name, content)
            self._array_name_by_content[key] = array_name
        return {"array": array_name, "dtype": array.dtype.name, "shape": list(array.shape)}

    def _replace_folders(self, text: str) -> str:
        """text with the folders of this computer replaced by their placeholders (then with "/" separators)."""
        replaced = text
        for folder, placeholder in self.placeholder_by_folder.items():
            replaced = replaced.replace(folder, placeholder)
        return replaced if replaced == text else replaced.replace(os.sep, "/")
