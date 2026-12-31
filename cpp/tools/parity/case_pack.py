"""Writing recorded cases as a fixture pack: the loop that the fixture tools of single functions share."""

from collections.abc import Mapping
from pathlib import Path
from typing import NamedTuple

from parity.fixture_pack import FixturePackWriter
from parity.stage_encoding import FixtureEncoder


class CaseRecord(NamedTuple):
    """One recorded call: the function, its inputs and what it returned."""

    function: str
    inputs: dict[str, object]
    output: object


def write_cases(folder: Path, recorded: Mapping[str, CaseRecord]) -> Path:
    """Write recorded as a fixture pack into folder (which must not exist yet); returns the folder."""
    folder.mkdir(parents=True)
    pack = FixturePackWriter(folder)
    encoder = FixtureEncoder(pack, {})
    for name, case in recorded.items():
        record = {
            "function": case.function,
            "inputs": {key: encoder.encode(value, f"{name}.in.{key}") for key, value in case.inputs.items()},
            "inputs_after": {},
            "output": encoder.encode(case.output, f"{name}.out"),
        }
        encoder.write_stage(name, record)
    pack.finish()
    return folder
