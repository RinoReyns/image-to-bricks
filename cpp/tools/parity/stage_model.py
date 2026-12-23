"""The final model of a recorded build, taken from the stage fixture of `pipeline.build_model` and written as
the model file next to it (docs/cpp_port/ARCHITECTURE.md, "Parity fixtures")."""

from pathlib import Path

from parity.model_json import model_to_json_text
from parity.stage_encoding import read_fixture_array, read_stage_record

from image_to_bricks.model import LegoModel, PlacedBrick

BUILD_MODEL_STAGE_NAME = "build_model"
MODEL_FILE_NAME = "build_model.model.json"


def load_final_model(case_dir: Path) -> LegoModel:
    """The model that the stage `build_model` in the pack of case_dir recorded as the output of `build_model`."""
    output = read_stage_record(case_dir, BUILD_MODEL_STAGE_NAME)["output"]
    return LegoModel(
        grid=read_fixture_array(case_dir, output["grid"]).astype(bool),
        bricks=[PlacedBrick(**brick) for brick in output["bricks"]],
        base_layers=output["base_layers"],
        base_color=output["base_color"],
        base_margin=output["base_margin"],
        accents=[tuple(accent) for accent in output["accents"]],
        front=output["front"],
    )


def write_final_model_file(case_dir: Path) -> Path:
    """Write the final model of the stage fixture in case_dir as the model file next to it (LF line ends on every OS);
    returns its path."""
    model_path = case_dir / MODEL_FILE_NAME
    model_path.write_text(model_to_json_text(load_final_model(case_dir)), encoding="utf-8", newline="\n")
    return model_path
