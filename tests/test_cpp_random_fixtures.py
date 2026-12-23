"""cpp/tools/parity/random_fixtures.py: the draws of the random replicas (parity_data/random), checked against the
committed files, against numpy and CPython themselves, and against the seeds the package uses (no mesh library
needed)."""

import inspect
import math
import os
import random
import sys
from decimal import Decimal, localcontext
from pathlib import Path

import numpy as np
import support

support.stub_mesh_libraries()
sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.fixture_compare import describe_stale_fixtures
from parity.fixture_pack import MAX_FIXTURE_FILE_BYTES, PACK_FILE_NAME
from parity.random_fixtures import FULL_DRAW_COUNT, RANDOM_FIXTURE_MAKERS, RANDOM_FOLDER_NAME, write_random_fixtures
from parity.stage_encoding import read_fixture_array, read_stage_record

from image_to_bricks.options import BaseOptions
from image_to_bricks.packing.joint_retile import RETILE_MAX_CELLS, SIZE_WEIGHT_POWER, sample_tilings

COMMITTED_PARITY_DATA = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data"
DECIMAL_DIGITS = 60  # far more than a double needs: the exact square root rounds correctly to the nearest double


def _write_fresh(prefix: str) -> Path:
    return write_random_fixtures(Path(support.make_temp_dir(prefix)))


def test_committed_fixtures_are_what_the_tool_writes() -> None:
    fresh = _write_fresh("random_fresh")
    committed = COMMITTED_PARITY_DATA / RANDOM_FOLDER_NAME
    assert describe_stale_fixtures(committed, fresh) == [], (
        "cpp/tests/parity_data/random is out of date: run python cpp/tools/parity/make_stage_fixtures.py"
    )


def test_every_replica_is_in_the_pack_with_lf_line_ends_and_files_under_the_size_limit() -> None:
    folder = _write_fresh("random_files")
    for replica_file in RANDOM_FIXTURE_MAKERS:
        record = read_stage_record(folder, replica_file)
        assert list(record) == ["function", "inputs", "inputs_after", "output"]
        assert record["inputs_after"] == {}
    assert b"\r" not in (folder / PACK_FILE_NAME).read_bytes()
    assert all(path.stat().st_size <= MAX_FIXTURE_FILE_BYTES for path in folder.iterdir())


def test_the_first_streams_use_the_seeds_of_the_package() -> None:
    folder = _write_fresh("random_seeds")
    numpy_stream = read_stage_record(folder, "legacy_random_state")["inputs"]["streams"][0]
    python_stream = read_stage_record(folder, "python_random")["inputs"]["streams"][0]
    assert numpy_stream["seed"] == BaseOptions().zone_seed
    assert python_stream["seed"] == inspect.signature(sample_tilings).parameters["seed"].default


def test_the_recorded_uniform_draws_are_numpys() -> None:
    folder = _write_fresh("random_uniform")
    record = read_stage_record(folder, "legacy_random_state")
    streams, draws = record["inputs"]["streams"], record["output"]["draws"]
    assert sum(call["draw_count"] for call in streams[0]["calls"]) == FULL_DRAW_COUNT
    for stream, recorded in zip(streams, draws, strict=True):
        random_state = np.random.RandomState(stream["seed"])
        expected = [random_state.uniform(call["low"], call["high"], call["draw_count"]) for call in stream["calls"]]
        assert read_fixture_array(folder, recorded).tobytes() == np.concatenate(expected).tobytes()


def test_the_recorded_random_draws_and_choices_are_cpythons() -> None:
    folder = _write_fresh("random_python")
    record = read_stage_record(folder, "python_random")
    sizes = read_fixture_array(folder, record["inputs"]["weight_list_sizes"]).tolist()
    weights = read_fixture_array(folder, record["inputs"]["all_weights"]).tolist()
    starts = [sum(sizes[:index]) for index in range(len(sizes))]
    weight_lists = [weights[start : start + size] for start, size in zip(starts, sizes, strict=True)]
    for index, stream in enumerate(record["inputs"]["streams"]):
        generator = random.Random(stream["seed"])
        randoms = [generator.random() for _ in range(stream["random_count"])]
        list_indices = read_fixture_array(folder, stream["weight_list_indices"]).tolist()
        chosen = [generator.choices(range(len(weight_lists[i])), weights=weight_lists[i])[0] for i in list_indices]
        assert read_fixture_array(folder, record["output"]["randoms"][index]).tolist() == randoms
        assert read_fixture_array(folder, record["output"]["chosen"][index]).tolist() == chosen


def test_pythons_area_power_is_correctly_rounded_for_every_area_of_the_retiling() -> None:
    """The C++ copy computes sqrt(area^3), which is correctly rounded; Python uses the platform's pow. They agree only
    where pow is correctly rounded: this test runs on every platform of the Python CI."""
    with localcontext(prec=DECIMAL_DIGITS):
        for area in range(1, RETILE_MAX_CELLS + 1):
            correctly_rounded = float(Decimal(area**3).sqrt())
            assert area**SIZE_WEIGHT_POWER == correctly_rounded == math.sqrt(float(area**3)), area


if __name__ == "__main__":
    support.run_tests(globals())
