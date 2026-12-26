"""cpp/tools/parity/l_accent_fixtures.py: what placement._swap_in_l_pieces makes of the anchor_merge pack's pieces
and what accents.apply_accents makes of the finished pieces (parity_data/l_accents), checked against the committed
files and against what the cases are meant to show. The golden cells come from the committed golden packs, the pieces
from the committed anchor_merge pack. Needs trimesh."""

import os
import sys
from functools import cache
from pathlib import Path
from typing import Any

import numpy as np
import support
from numpy.typing import NDArray

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.fixture_compare import describe_stale_fixtures
from parity.fixture_pack import MAX_FIXTURE_FILE_BYTES, PACK_FILE_NAME, read_pack
from parity.l_accent_fixtures import ACCENTS_FUNCTION, L_ACCENTS_FOLDER_NAME, L_FUNCTION, cases
from parity.l_accent_scenes import L_SCENE, MERGE_SCENE, NONE_VALUE
from parity.placement_fixtures import write_records
from parity.stage_encoding import read_stage_record

from image_to_bricks.stock import Stock

PARITY_DATA_DIR = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data"
COMMITTED_L_ACCENTS = PARITY_DATA_DIR / L_ACCENTS_FOLDER_NAME
NOTCH, HEIGHT = 7, 5  # columns of a piece row
BRICK_HEIGHT = 3
CANDIDATE_GAIN, CANDIDATE_COLOUR, CANDIDATE_VISIBLE_COLOUR = 0, 6, 7  # columns of a candidate row
FIVE_PIECES_SAVED = 5


@cache
def _public_stock() -> Stock:
    with support.quiet_stdout():
        return Stock.from_csv(os.path.join(support.PUBLIC_FIXTURES_DIR, "stock.csv"))


@cache
def _cases() -> dict[str, Any]:
    return dict(cases(PARITY_DATA_DIR, _public_stock()))


@cache
def _fresh_folder() -> Path:
    destination = Path(support.make_temp_dir("l_accents_fresh"))
    return write_records(destination / L_ACCENTS_FOLDER_NAME, _cases())


def _names(function: str) -> list[str]:
    return [name for name, case in _cases().items() if case.function == function]


def _l_pieces(name: str) -> NDArray[np.int32]:
    pieces: NDArray[np.int32] = _cases()[name].output.pieces
    return pieces[pieces[:, NOTCH] >= 0]


def test_committed_fixtures_are_what_the_tool_writes() -> None:
    assert describe_stale_fixtures(COMMITTED_L_ACCENTS, _fresh_folder()) == [], (
        "cpp/tests/parity_data/l_accents is out of date: run python cpp/tools/parity/make_stage_fixtures.py"
    )


def test_every_case_is_in_the_pack_with_lf_line_ends_and_files_under_the_size_limits() -> None:
    folder = _fresh_folder()
    assert read_pack(folder).case_names == sorted(_cases())
    text = (folder / PACK_FILE_NAME).read_bytes()
    assert b"\r" not in text
    assert all(path.stat().st_size <= MAX_FIXTURE_FILE_BYTES for path in folder.iterdir())


def test_an_l_case_names_its_anchor_merge_case_and_an_accent_case_its_l_case() -> None:
    assert read_stage_record(_fresh_folder(), "robot_own")["inputs"] == {"anchor_merge_case": "robot_own"}
    assert read_stage_record(_fresh_folder(), "accents_robot")["inputs"]["l_case"] == "robot_own"


def test_the_l_pass_places_corner_plates_and_bricks_and_hidden_places_take_any_colour() -> None:
    placed = np.concatenate([_l_pieces(name) for name in _names(L_FUNCTION)])
    assert set(placed[:, HEIGHT].tolist()) == {1, BRICK_HEIGHT}
    assert set(placed[:, NOTCH].tolist()) == {0, 1, 2, 3}
    candidates = np.concatenate([_cases()[name].output.candidates for name in _names(L_FUNCTION)])
    hidden = candidates[candidates[:, CANDIDATE_VISIBLE_COLOUR] == NONE_VALUE]
    assert len(hidden) > 0
    assert (hidden[:, CANDIDATE_COLOUR] != NONE_VALUE).all()


def test_the_skip_box_and_the_extra_l_pieces_change_the_result() -> None:
    assert not np.array_equal(_cases()["robot_own"].output.pieces, _cases()["robot_skip"].output.pieces)
    for model in ("robot", "frog", "bear"):
        assert len(_l_pieces(f"{model}_l_rich")) > len(_l_pieces(f"{model}_own")), model


def test_the_accents_take_every_path() -> None:
    texts = [text for name in _names(ACCENTS_FUNCTION) for text in _cases()[name].output.texts]
    assert any("(give --front)" in text for text in texts)
    assert any("lies across the front" in text for text in texts)
    assert any("merged" in text for text in texts)
    assert not any("never placed" in text for text in texts)
    owned = _cases()["accents_robot"].inputs_after["owned"]
    assert len(owned) > 0


def test_the_merge_scene_merges_two_plates() -> None:
    for name in (f"{MERGE_SCENE}_1x2", f"{MERGE_SCENE}_2x1"):
        assert len(_cases()[name].output.replaced) == 2, name


def test_the_block_scene_saves_many_pieces_with_a_brick_l_and_a_box_beside_it_changes_nothing() -> None:
    scene = _cases()[L_SCENE].output
    assert scene.candidates[:, CANDIDATE_GAIN].max() >= FIVE_PIECES_SAVED
    assert BRICK_HEIGHT in _l_pieces(L_SCENE)[:, HEIGHT].tolist()
    assert np.array_equal(scene.pieces, _cases()[f"{L_SCENE}_skip_beside"].output.pieces)


def test_the_merge_scenes_try_rows_first_and_never_merge_an_l_piece() -> None:
    assert _cases()["accent_merge_row_order"].output.plate[0, :2].tolist() == [1, 0]
    assert _cases()["accent_merge_l_piece"].output is None


if __name__ == "__main__":
    support.run_tests(globals())
