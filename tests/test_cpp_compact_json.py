"""cpp/tools/parity/compact_json.py: the text of the cases in cases.json is short and parses to the same value, and
every committed pack is written this way (a pack written by the old `indent=1` text is found), on synthetic data."""

import json
import os
import sys
from pathlib import Path

import support

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.compact_json import INLINE_MAX_CHARS, compact_json_text
from parity.fixture_pack import MAX_FIXTURE_FILE_BYTES, PACK_FILE_NAME, _pack_text, parse_pack_text

_PARITY_DATA = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data"
_BRICK = {"x": 5, "y": 4, "z": 2, "w": 1, "d": 2, "h_plates": 3, "color": 6, "notch": -1}


def _lines(value: object) -> list[str]:
    return compact_json_text(value).split("\n")


def test_a_list_of_numbers_is_one_line_however_long() -> None:
    numbers = list(range(500))
    assert len(_lines({"shape": numbers})) == 3
    assert _lines(numbers) == [json.dumps(numbers)]


def test_a_short_object_is_one_line_and_a_brick_list_has_one_line_per_brick() -> None:
    lines = _lines({"bricks": [_BRICK] * 4})
    assert len(lines) == 2 + 4 + 2  # "{" and the key, four bricks, "]" and "}"
    brick_line = json.dumps(_BRICK, separators=(", ", ": "))
    assert [line.strip().rstrip(",") for line in lines[2:6]] == [brick_line] * 4


def test_a_long_object_has_one_member_per_line() -> None:
    long_object = {f"key_{number}": number for number in range(INLINE_MAX_CHARS)}
    assert len(_lines(long_object)) == len(long_object) + 2


def test_the_text_parses_to_the_same_value_as_json_dumps() -> None:
    document = {
        "a": [1, 2.5, -3, True, False, None, 'text with \u00e9 and "quotes"'],
        "b": {"nested": {"list": [[1, 2], [3, 4]], "empty_list": [], "empty_object": {}}, "z": [_BRICK] * 30},
        "c": [{"k": list(range(60))}] * 3,
    }
    assert json.loads(compact_json_text(document)) == document
    assert json.loads(compact_json_text(document, depth=3)) == document


def test_floats_keep_their_digits() -> None:
    values = [0.1, 1e-300, 1.7976931348623157e308, -0.0, 1 / 3]
    assert json.loads(compact_json_text(values)) == values
    assert compact_json_text(values) == json.dumps(values)


def test_nan_and_infinity_are_refused() -> None:
    for value in (float("nan"), float("inf")):
        try:
            compact_json_text([value])
        except ValueError:
            continue
        raise AssertionError(f"{value} was written")


# The most lines one cases.json may have (frog, the biggest golden pack, has 4 024). A pack over it stores what could be
# read or computed instead: see CHECK_LESSONS.md "Fixture size". Raise it only with the user's yes.
MAX_PACK_LINES = 4_100


def test_every_committed_pack_stays_under_the_line_budget() -> None:
    packs = sorted(_PARITY_DATA.glob(f"*/{PACK_FILE_NAME}"))
    assert packs
    too_long = {path.parent.name: n for path in packs if (n := len(path.read_text().splitlines())) > MAX_PACK_LINES}
    assert not too_long, f"over {MAX_PACK_LINES} lines: {too_long} (CHECK_LESSONS.md, Fixture size)"


def test_every_committed_pack_is_written_compactly_and_fits_one_file() -> None:
    packs = sorted(_PARITY_DATA.glob(f"*/{PACK_FILE_NAME}"))
    assert packs
    for path in packs:
        text = path.read_bytes()
        pack = parse_pack_text(path.parent, text)
        assert text == _pack_text(pack.location_by_array, pack.record_by_case), f"{path.parent.name} is not compact"
        assert len(text) <= MAX_FIXTURE_FILE_BYTES


if __name__ == "__main__":
    support.run_tests(globals())
