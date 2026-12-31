"""Record the C++ parity fixtures (cpp/tests/parity_data) from the real Python pipeline.

    python cpp/tools/parity/make_stage_fixtures.py           record the fixtures anew (replaces parity_data)
    python cpp/tools/parity/make_stage_fixtures.py --check   fail (exit 1) when the committed fixtures are stale

A step that ports another function adds it to RECORDED_FUNCTIONS and records again.
"""

import argparse
import contextlib
import os
import shutil
import sys
import tempfile
from collections.abc import Sequence
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))  # cpp/tools, for the package parity
sys.path.insert(0, str(Path(__file__).resolve().parents[3]))  # the project folder, for image_to_bricks
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tests"))  # the golden cases and their helpers

import support
import test_golden_builds
from parity.anchor_merge_fixtures import write_anchor_merge_fixtures
from parity.assembly_fixtures import write_assembly_fixtures
from parity.base_layout_fixtures import write_base_layout_fixtures
from parity.build_order_fixtures import write_build_order_fixtures
from parity.cli_option_fixtures import write_cli_options_file
from parity.colour_cleanup_fixtures import write_colour_cleanup_fixtures
from parity.colour_fixtures import write_colour_fixtures
from parity.colour_sampling_fixtures import write_colour_sampling_fixtures
from parity.fixture_compare import describe_stale_fixtures
from parity.fixture_pack import FixturePackWriter
from parity.gap_fix_fixtures import write_gap_fix_fixtures
from parity.hand_edit_fixtures import write_hand_edit_fixtures
from parity.l_accent_fixtures import write_l_accent_fixtures
from parity.layer_packer_fixtures import write_layer_packer_fixtures
from parity.mesh_edit_fixtures import write_mesh_edit_fixtures, write_rotation_matrix_fixture
from parity.mesh_fixtures import write_mesh_fixtures
from parity.numeric_fixtures import write_numeric_fixtures
from parity.option_defaults import write_option_defaults_file
from parity.packing_chain_fixtures import write_packing_chain_fixtures
from parity.palette_fixtures import write_palette_fixtures
from parity.placement_fixtures import write_placement_fixtures
from parity.random_fixtures import write_random_fixtures
from parity.shape_edit_fixtures import write_shape_edit_fixtures
from parity.stability_fixtures import write_stability_fixtures
from parity.stage_encoding import FixtureEncoder
from parity.stage_model import write_final_model_file
from parity.stage_recording import StageRecorder, Target
from parity.surface_colour_fixtures import write_surface_colour_fixtures
from parity.tie_repair_fixtures import write_tie_repair_fixtures
from parity.voxel_fixtures import write_voxel_fixtures
from parity.voxel_grid_fixtures import write_voxel_grid_fixtures

from image_to_bricks import cli, pipeline
from image_to_bricks.instructions.outputs_handler import load_model, save_model
from image_to_bricks.options import BuildOptions
from image_to_bricks.stock import Stock

PARITY_DATA_DIR = Path(support.PROJECT_DIR) / "cpp" / "tests" / "parity_data"
FIXTURES_DIR = Path(support.PUBLIC_FIXTURES_DIR)
PUBLIC_STOCK_FILE_NAME = "stock.csv"
# Each function is patched in the namespace its caller looks it up in.
RECORDED_FUNCTIONS: tuple[Target, ...] = (
    ("image_to_bricks.cli", "load_stock"),
    ("image_to_bricks.pipeline", "build_model"),
    ("image_to_bricks.pipeline", "load_mesh"),
    ("image_to_bricks.pipeline", "rotate_mesh"),
    ("image_to_bricks.pipeline", "scale_mesh"),
    ("image_to_bricks.pipeline", "voxelize_mesh"),
    ("image_to_bricks.mesh.voxelize", "downsample_voxels"),
    ("image_to_bricks.pipeline", "thicken_thin"),
    ("image_to_bricks.pipeline", "widen_joints"),
    ("image_to_bricks.pipeline", "thicken_sheets"),
    ("image_to_bricks.pipeline", "add_prop"),
    ("image_to_bricks.pipeline", "assign_voxel_colors"),
    ("image_to_bricks.colours.colour_sampling", "_sample_surface_rgb"),
    ("image_to_bricks.colours.colour_sampling", "enhance_colors"),
    ("image_to_bricks.colours.colour_sampling", "cluster_to_lego"),
    ("image_to_bricks.colours.colour_sampling", "trim_ring_mask"),
    ("image_to_bricks.colours.colour_sampling", "snap_trim_to_rings"),
    ("image_to_bricks.colours.colour_sampling", "recolour_from_neighbours"),
    ("image_to_bricks.colours.colour_sampling", "smooth_lego_colors"),
    ("image_to_bricks.colours.colour_sampling", "absorb_small_color_regions_3d"),
    ("image_to_bricks.colours.colour_sampling", "apply_automatic_colour_cleanup"),
    ("image_to_bricks.colours.trim_snap", "clear_strays"),
    ("image_to_bricks.colours.colour_sampling", "apply_color_overrides"),
    ("image_to_bricks.colours.colour_sampling", "_finish_colours"),
    ("image_to_bricks.pipeline", "carve_cape_gap"),
    ("image_to_bricks.pipeline", "fix_gaps_and_pinholes"),
    ("image_to_bricks.pipeline", "surface_mask"),
    ("image_to_bricks.pipeline", "voxels_to_lego_units"),
    ("image_to_bricks.pipeline", "choose_base_margin"),
    ("image_to_bricks.pipeline", "add_base"),
    ("image_to_bricks.pipeline", "optimize_brick_placement"),
    ("image_to_bricks.pipeline", "apply_accents"),
    ("image_to_bricks.pipeline", "fill_base_from_spare_pieces"),
)

# Golden cases that test the colour path only: the packing stages and the model file are not recorded for them, and
# build_model is recorded without its output (its inputs give the chained voxel test the options). robot, frog and
# bear cover packing; the brick lists would add about 11 000 lines per case.
COLOUR_ONLY_CASES = frozenset({"textured_robot"})
PACKING_FUNCTION_NAMES = frozenset({"optimize_brick_placement", "apply_accents", "fill_base_from_spare_pieces"})
OUTPUTS_LEFT_OUT = frozenset({"build_model"})


def recorded_functions(case_name: str) -> tuple[Target, ...]:
    """The functions recorded for one golden case: all of RECORDED_FUNCTIONS, without the packing stages for a
    colour-only case."""
    if case_name not in COLOUR_ONLY_CASES:
        return RECORDED_FUNCTIONS
    return tuple(target for target in RECORDED_FUNCTIONS if target[1] not in PACKING_FUNCTION_NAMES)


def record_case(case: dict[str, object], case_dir: Path, work_dir: Path) -> None:
    """Build one golden case through the command line of the package and record its stages into case_dir (which must
    not exist). The build stops after the model: no instructions are written. work_dir takes the build's own files;
    <work_dir>/model.pkl is the built model."""
    case_dir.mkdir(parents=True)
    outdir = work_dir / "out"
    outdir.mkdir(parents=True)
    arguments = test_golden_builds.resolve_arguments(case, str(FIXTURES_DIR), str(outdir))
    placeholders = {str(outdir): "{outdir}", str(FIXTURES_DIR): "{fixtures}"}
    pack = FixturePackWriter(case_dir)
    left_out = OUTPUTS_LEFT_OUT if case["name"] in COLOUR_ONLY_CASES else frozenset()
    recorder = StageRecorder(FixtureEncoder(pack, placeholders), left_out)

    def build_without_outputs(
        build_input: pipeline.BuildInput,
        build_outdir: str,
        options: BuildOptions,
        stock: Stock | None = None,
        **_output_settings: object,
    ) -> None:
        model = pipeline.build_model(build_input, build_outdir, options=options, stock=stock)
        save_model(model, str(work_dir / "model.pkl"))

    with (
        support.module_settings(cli, run_pipeline=build_without_outputs),
        recorder.patched(recorded_functions(str(case["name"]))),
    ):
        cli.main([*arguments, "--no-log"])
    pack.finish()


def verify_recorded_build(case: dict[str, object], work_dir: Path) -> None:
    """Fail unless the recorded build is the frozen golden build: recording must not change what is built."""
    expected_path = test_golden_builds.expected_path(str(FIXTURES_DIR), case, test_golden_builds.FINGERPRINT_SUFFIX)
    expected = Path(expected_path).read_text(encoding="utf-8").strip()
    actual = support.fingerprint_model(load_model(str(work_dir / "model.pkl")))
    if actual != expected:
        raise AssertionError(f"{case['name']}: the recorded build is not the golden build (fingerprint differs)")


def record_all_cases(destination: Path) -> None:
    """Record every public golden case into destination/<case>/, the option defaults and the command line
    options into destination, the numeric fixtures into destination/numeric/, the GLB cases into destination/mesh/,
    the mesh edits into
    destination/mesh_edits/ and destination/mesh_rotation/, the voxel cases into destination/voxels/ and
    destination/voxel_grids/, the shape edits into destination/shape_edits/, the gap fixes into
    destination/gap_fixes/, the random ones into destination/random/, the colour ones into destination/colour/, the
    colour sampling ones into destination/colour_sampling/ and destination/surface_colours/, the palette ones into
    destination/palette_matching/, the colour clean-up ones into destination/colour_cleanup/, the layer packer ones into
    destination/layer_packer/, the figure packing ones into destination/placement/, the assembly ones into
    destination/assembly/, the chained packing ones into destination/packing_chain/, the hand-built base ones into
    destination/base_layout/, the stability ones into destination/stability/ and the build order ones into
    destination/build_order/; fails when the installed
    libraries are not the ones the goldens were frozen with."""
    for case in test_golden_builds.load_cases(str(FIXTURES_DIR)):
        test_golden_builds.fail_if_frozen_elsewhere(case, str(FIXTURES_DIR))
        print(f"recording {case['name']} ...", flush=True)
        with tempfile.TemporaryDirectory(prefix="bricks_parity_") as work_dir:
            with open(os.devnull, "w", encoding="utf-8") as devnull, contextlib.redirect_stdout(devnull):
                record_case(case, destination / str(case["name"]), Path(work_dir))
            if case["name"] not in COLOUR_ONLY_CASES:
                write_final_model_file(destination / str(case["name"]))
            verify_recorded_build(case, Path(work_dir))
    write_option_defaults_file(destination)
    write_cli_options_file(destination)
    write_mesh_fixtures(destination)
    write_mesh_edit_fixtures(destination, FIXTURES_DIR)
    write_rotation_matrix_fixture(destination)
    write_voxel_fixtures(destination)
    write_voxel_grid_fixtures(destination)
    write_shape_edit_fixtures(destination)
    write_gap_fix_fixtures(destination)
    write_numeric_fixtures(destination)
    write_random_fixtures(destination)
    write_colour_fixtures(destination)
    write_colour_sampling_fixtures(destination)
    write_surface_colour_fixtures(destination)
    write_palette_fixtures(destination)
    write_colour_cleanup_fixtures(destination)
    write_hand_edit_fixtures(destination)
    public_stock = load_public_stock()
    write_layer_packer_fixtures(destination, destination, public_stock)
    write_placement_fixtures(destination, destination, public_stock)
    write_assembly_fixtures(destination, destination, public_stock)
    write_tie_repair_fixtures(destination, destination, public_stock)
    write_anchor_merge_fixtures(destination, destination, public_stock)
    write_l_accent_fixtures(destination, destination, public_stock)
    write_packing_chain_fixtures(destination, public_stock)
    write_base_layout_fixtures(destination)
    write_stability_fixtures(destination)
    write_build_order_fixtures(destination, destination, public_stock)


def load_public_stock() -> Stock:
    """The public stock.csv of the golden cases, without the lines Stock.from_csv prints."""
    with open(os.devnull, "w", encoding="utf-8") as devnull, contextlib.redirect_stdout(devnull):
        return Stock.from_csv(str(FIXTURES_DIR / PUBLIC_STOCK_FILE_NAME))


def check_committed_fixtures(committed_root: Path, fresh_root: Path) -> int:
    """Print how the committed fixtures differ from the fresh ones; returns the exit code."""
    problems = describe_stale_fixtures(committed_root, fresh_root)
    if not problems:
        print("parity fixtures are up to date")
        return 0
    print("\n".join(problems))
    print(f"{len(problems)} parity fixture files are stale: run python cpp/tools/parity/make_stage_fixtures.py")
    return 1


def replace_fixtures(committed_root: Path, fresh_root: Path) -> None:
    """Replace the folder of committed fixtures by the fresh ones."""
    if committed_root.exists():
        shutil.rmtree(committed_root)
    shutil.copytree(fresh_root, committed_root)
    print(f"wrote {committed_root}")


def main(argv: Sequence[str] | None = None) -> int:
    """Command line; returns the exit code."""
    parser = argparse.ArgumentParser(description="Record the stage fixtures of the C++ port from the Python pipeline.")
    parser.add_argument("--check", action="store_true", help="change nothing; fail when the committed ones are stale")
    parser.add_argument(
        "--keep-fresh",
        type=Path,
        metavar="FOLDER",
        help="also leave the freshly recorded fixtures in this new folder (CI uploads them when --check fails)",
    )
    arguments = parser.parse_args(argv)
    if arguments.keep_fresh is not None and arguments.keep_fresh.exists():
        parser.error(f"--keep-fresh {arguments.keep_fresh}: the folder exists already, name a new one")
    with tempfile.TemporaryDirectory(prefix="bricks_parity_fresh_") as temp_dir:
        fresh_root = arguments.keep_fresh or Path(temp_dir) / "parity_data"
        record_all_cases(fresh_root)
        if arguments.check:
            return check_committed_fixtures(PARITY_DATA_DIR, fresh_root)
        replace_fixtures(PARITY_DATA_DIR, fresh_root)
    return 0


if __name__ == "__main__":
    sys.exit(main())
