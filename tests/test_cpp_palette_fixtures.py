"""cpp/tools/parity/palette_fixtures.py: OpenCV's k-means, CIEDE2000, nearest colours, enhance_colors, cluster_to_lego
and map_regions_to_lego (parity_data/palette_matching), checked against the committed files and against what the cases
are meant to show. Needs OpenCV."""

import os
import shutil
import subprocess
import sys
from functools import cache
from pathlib import Path

import numpy as np
import support

sys.path.insert(0, os.path.join(support.PROJECT_DIR, "cpp", "tools"))

from parity.fixture_compare import describe_stale_fixtures
from parity.fixture_pack import MAX_FIXTURE_FILE_BYTES, PACK_FILE_NAME, FixturePack, read_pack
from parity.palette_fixtures import (
    EQUAL_GROUP_SIZES,
    KMEANS_FRACTION_BITS,
    KMEANS_FUNCTION,
    MODULE,
    PALETTE_FOLDER_NAME,
    cases,
    write_palette_fixtures,
)

OTHER_CPU_BLAS_KERNEL = "Nehalem"  # an OpenBLAS kernel every x86-64 CPU runs, whose dot products add differently
COMMITTED_FOLDER = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data" / PALETTE_FOLDER_NAME
COLOUR_LIMIT_OF_THE_EQUAL_CASE = 7


@cache
def _fresh_folder() -> Path:
    return write_palette_fixtures(Path(support.make_temp_dir("palette_fresh")))


def test_committed_fixtures_are_what_the_tool_writes() -> None:
    assert describe_stale_fixtures(COMMITTED_FOLDER, _fresh_folder()) == [], (
        "cpp/tests/parity_data/palette_matching is out of date: run python cpp/tools/parity/make_stage_fixtures.py"
    )


def test_two_runs_write_the_same_bytes() -> None:
    second = write_palette_fixtures(Path(support.make_temp_dir("palette_second")))
    assert describe_stale_fixtures(_fresh_folder(), second) == []


def test_another_openblas_kernel_writes_the_same_bytes() -> None:
    """np.linalg.norm of the region growing goes through OpenBLAS: its result must not depend on the kernel."""
    folder = support.make_temp_dir("palette_other_kernel")
    script = (
        "import sys; from pathlib import Path; sys.path.insert(0, sys.argv[1]);"
        "from parity.palette_fixtures import write_palette_fixtures;"
        "write_palette_fixtures(Path(sys.argv[2]))"
    )
    tools_folder = os.path.join(support.PROJECT_DIR, "cpp", "tools")
    environment = {**os.environ, "OPENBLAS_CORETYPE": OTHER_CPU_BLAS_KERNEL}
    subprocess.run(
        [sys.executable, "-c", script, tools_folder, folder], cwd=support.PROJECT_DIR, env=environment, check=True
    )
    assert describe_stale_fixtures(_fresh_folder(), Path(folder) / PALETTE_FOLDER_NAME) == []


def test_every_case_is_in_the_pack_with_lf_line_ends_and_files_under_the_size_limit() -> None:
    folder = _fresh_folder()
    assert read_pack(folder).case_names == sorted(cases())
    assert b"\r" not in (folder / PACK_FILE_NAME).read_bytes()
    assert all(path.stat().st_size <= MAX_FIXTURE_FILE_BYTES for path in folder.iterdir())


def test_every_ported_function_has_cases() -> None:
    assert {case.function for case in cases().values()} == {
        KMEANS_FUNCTION,
        f"{MODULE}.ciede2000",
        f"{MODULE}.nearest_lego_color",
        f"{MODULE}.enhance_colors",
        f"{MODULE}.cluster_to_lego",
        f"{MODULE}.map_regions_to_lego",
    }


def test_kmeans_points_are_exact_binary_fractions() -> None:
    """Integer draws scaled by a power of two: every platform reads the same float32 values."""
    for case in cases().values():
        if case.function == KMEANS_FUNCTION:
            points = np.asarray(case.inputs["points"], np.float64)
            assert np.all(np.ldexp(points, KMEANS_FRACTION_BITS) == np.round(np.ldexp(points, KMEANS_FRACTION_BITS)))


def test_the_equal_sizes_case_needs_a_stable_sort() -> None:
    """The colour limit cuts between equal group sizes: a sort that reorders equal sizes keeps other colours."""
    sizes = np.array(EQUAL_GROUP_SIZES)
    stable = np.argsort(-sizes, kind="stable")[:COLOUR_LIMIT_OF_THE_EQUAL_CASE]
    reversed_ties = np.lexsort((-np.arange(sizes.size), -sizes))[:COLOUR_LIMIT_OF_THE_EQUAL_CASE]
    assert set(stable) != set(reversed_ties)


def _copy_with_scaled_array(array_name: str, factor: float) -> Path:
    """A copy of the fresh fixtures with one float32 array multiplied by factor."""
    copy = Path(support.make_temp_dir("palette_scaled")) / PALETTE_FOLDER_NAME
    shutil.copytree(_fresh_folder(), copy)
    pack: FixturePack = read_pack(copy)
    place = pack.location_by_array[array_name]
    with (copy / place.file).open("r+b") as stream:
        stream.seek(place.offset)
        values = np.frombuffer(stream.read(place.size), "<f4") * np.float32(factor)
        stream.seek(place.offset)
        stream.write(values.astype("<f4").tobytes())
    return copy


def test_other_platforms_may_change_the_distances_within_d4_only() -> None:
    """D4: numpy's float32 maths differs by CPU and OS; --check accepts CIEDE2000 distances within 1e-5 (relative)."""
    near = _copy_with_scaled_array("ciede2000_seeded_pairs.out", 1 + 1e-6)
    assert describe_stale_fixtures(_fresh_folder(), near) == []
    far = _copy_with_scaled_array("ciede2000_seeded_pairs.out", 1 + 1e-4)
    assert describe_stale_fixtures(_fresh_folder(), far) != []
    other_array = _copy_with_scaled_array("kmeans_package_call.in.points", 1 + 1e-6)
    assert describe_stale_fixtures(_fresh_folder(), other_array) != [], "every other float32 array stays exact"


if __name__ == "__main__":
    support.run_tests(globals())
