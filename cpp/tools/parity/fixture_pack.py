"""The pack: how the cases and arrays of one folder of parity fixtures are stored in a few files.

A folder of parity_data holds `cases.json` and `arrays.0.bin`, `arrays.1.bin`, ... (the pack):

- `cases.json`: {"format": PACK_FORMAT, "arrays": {name: {"file", "offset", "size"}}, "cases": {name: record}}. A
  record is what one recorded call gives (stage_encoding.py): "function", "inputs", "inputs_after", "output". An
  array of a record is {"array": name, "dtype", "shape"}; the name finds its place in "arrays".
- `arrays.<n>.bin`: the raw little-endian arrays, each at a multiple of ARRAY_ALIGNMENT_BYTES, in the order of their
  names. A file never grows past MAX_FIXTURE_FILE_BYTES.

Cases and arrays are sorted by name, so a pack depends on its content only, not on the order of recording.
"""

import functools
import json
from collections.abc import Mapping
from dataclasses import dataclass
from pathlib import Path
from typing import Any

import numpy as np
from numpy.typing import NDArray

MAX_FIXTURE_FILE_BYTES = 1024 * 1024  # the limit of the pre-commit hook check-added-large-files
PACK_FILE_NAME = "cases.json"
BLOB_FILE_NAME_TEMPLATE = "arrays.{}.bin"
PACK_FORMAT = "itb-fixture-pack-1"
ARRAY_ALIGNMENT_BYTES = 8
JSON_INDENT_SPACES = 1  # the indentation of the cases


@dataclass(frozen=True)
class ArrayLocation:
    """Where the bytes of one array are: a blob file of the folder, the offset in it and the number of bytes."""

    file: str
    offset: int
    size: int


def _aligned(offset: int) -> int:
    return -(-offset // ARRAY_ALIGNMENT_BYTES) * ARRAY_ALIGNMENT_BYTES


class FixturePackWriter:
    """Collects the cases and arrays of one folder and writes the pack with finish()."""

    def __init__(self, folder: Path) -> None:
        """folder: where the pack goes; it must exist when finish() runs."""
        self.folder = folder
        self._record_by_case: dict[str, object] = {}
        self._content_by_array: dict[str, bytes] = {}

    @property
    def array_count(self) -> int:
        """How many arrays have been added."""
        return len(self._content_by_array)

    def add_case(self, case_name: str, record: Mapping[str, object]) -> None:
        """A case; ValueError for a name used before or a value that is not JSON (NaN and infinity included)."""
        if case_name in self._record_by_case:
            raise ValueError(f"{self.folder.name}: the case {case_name} is recorded twice")
        json.dumps(record, allow_nan=False)
        self._record_by_case[case_name] = record

    def add_array(self, array_name: str, content: bytes) -> None:
        """The little-endian bytes of an array; ValueError for a name used before or for more than one file can hold."""
        if array_name in self._content_by_array:
            raise ValueError(f"{self.folder.name}: the array {array_name} is stored twice")
        if len(content) > MAX_FIXTURE_FILE_BYTES:
            raise ValueError(
                f"{array_name}: {len(content)} bytes, a fixture file may have at most {MAX_FIXTURE_FILE_BYTES}"
            )
        self._content_by_array[array_name] = content

    def finish(self) -> None:
        """Write cases.json and the blob files into the folder."""
        locations, blobs = self._lay_out_arrays()
        for number, blob in enumerate(blobs):
            (self.folder / BLOB_FILE_NAME_TEMPLATE.format(number)).write_bytes(bytes(blob))
        text = _pack_text(locations, self._record_by_case)
        if len(text) > MAX_FIXTURE_FILE_BYTES:
            raise ValueError(
                f"{self.folder.name}/{PACK_FILE_NAME}: {len(text)} bytes, at most {MAX_FIXTURE_FILE_BYTES}"
            )
        (self.folder / PACK_FILE_NAME).write_bytes(text)

    def _lay_out_arrays(self) -> tuple[dict[str, ArrayLocation], list[bytearray]]:
        """Every array at a place in a blob, in the order of the names; a new blob when the next array would not fit."""
        locations: dict[str, ArrayLocation] = {}
        blobs: list[bytearray] = []
        for array_name in sorted(self._content_by_array):
            content = self._content_by_array[array_name]
            if not blobs or _aligned(len(blobs[-1])) + len(content) > MAX_FIXTURE_FILE_BYTES:
                blobs.append(bytearray())
            blob = blobs[-1]
            blob.extend(bytes(_aligned(len(blob)) - len(blob)))
            locations[array_name] = ArrayLocation(
                BLOB_FILE_NAME_TEMPLATE.format(len(blobs) - 1), len(blob), len(content)
            )
            blob.extend(content)
        return locations, blobs


def _pack_text(locations: Mapping[str, ArrayLocation], record_by_case: Mapping[str, object]) -> bytes:
    """The text of cases.json: one line per array, the cases indented (LF line ends, a final newline)."""
    array_lines = ",\n".join(
        f"  {json.dumps(name)}: "
        + json.dumps({"file": place.file, "offset": place.offset, "size": place.size}, separators=(", ", ": "))
        for name, place in locations.items()
    )
    cases = json.dumps(dict(sorted(record_by_case.items())), indent=JSON_INDENT_SPACES, allow_nan=False)
    arrays = f"{{\n{array_lines}\n }}" if array_lines else "{}"
    text = f'{{\n "format": {json.dumps(PACK_FORMAT)},\n "arrays": {arrays},\n "cases": {cases}\n}}\n'
    return text.encode("utf-8")


@dataclass(frozen=True)
class FixturePack:
    """A pack read from a folder: its cases, and where the arrays are."""

    folder: Path
    record_by_case: dict[str, Any]
    location_by_array: dict[str, ArrayLocation]

    @property
    def case_names(self) -> list[str]:
        """The names of the cases, sorted."""
        return sorted(self.record_by_case)

    def read_array(self, entry: Mapping[str, Any]) -> NDArray[Any]:
        """The array an encoded entry ({"array", "dtype", "shape"}) names."""
        place = self.location_by_array[entry["array"]]
        dtype = np.dtype(entry["dtype"]).newbyteorder("<")
        with (self.folder / place.file).open("rb") as stream:
            stream.seek(place.offset)
            raw = np.frombuffer(stream.read(place.size), dtype=dtype)
        return raw.reshape(entry["shape"])


def parse_pack_text(folder: Path, text: bytes) -> FixturePack:
    """The pack that the text of a cases.json describes; ValueError when it is not a pack of the known format."""
    document = json.loads(text)
    if document.get("format") != PACK_FORMAT:
        raise ValueError(f"{folder.name}/{PACK_FILE_NAME}: not a {PACK_FORMAT} file")
    locations = {name: ArrayLocation(**place) for name, place in document["arrays"].items()}
    return FixturePack(folder, document["cases"], locations)


@functools.lru_cache(maxsize=64)
def _read_pack_cached(folder: Path, modified_ns: int, size: int) -> FixturePack:
    del modified_ns, size  # they only make a changed file a new key
    return parse_pack_text(folder, (folder / PACK_FILE_NAME).read_bytes())


def read_pack(folder: Path) -> FixturePack:
    """The pack in folder (read again when its cases.json changed)."""
    status = (folder / PACK_FILE_NAME).stat()
    return _read_pack_cached(folder, status.st_mtime_ns, status.st_size)
