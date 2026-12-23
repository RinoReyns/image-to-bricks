"""The defaults of the build options as a parity fixture, `cpp/tests/parity_data/option_defaults.json`: the C++ test
compares every value with the defaults of cpp/include/itb/core/options.hpp.

The file has two parts: "build_options" is `BuildOptions()` (the same JSON form as the "options" value of a stage
fixture, see stage_encoding.py) and "layered_base_options" is `LayeredBaseOptions(hidden_layers=0)`, because the
defaults of that group are never reached through `BuildOptions()` (its `layered` is None; `hidden_layers` has no
default, the fixture uses 0). `make_stage_fixtures.py` writes the file and `--check` finds it stale.
"""

import json
from pathlib import Path

from parity.fixture_pack import FixturePackWriter
from parity.stage_encoding import FixtureEncoder, write_fixture_file

from image_to_bricks.base.base_packer import LayeredBaseOptions
from image_to_bricks.options import BuildOptions

OPTION_DEFAULTS_FILE_NAME = "option_defaults.json"
JSON_INDENT_SPACES = 1  # the indentation of the stage files


def encode_option_values(value: object) -> object:
    """The fixture JSON form of option values; TypeError when they hold an array, which has no place in options."""
    pack = FixturePackWriter(Path(OPTION_DEFAULTS_FILE_NAME))  # nothing is written: option values hold no arrays
    encoded = FixtureEncoder(pack, {}).encode(value, "options")
    if pack.array_count:
        raise TypeError("option values must not hold arrays")
    return encoded


def option_defaults_text() -> str:
    """The text of the fixture file (LF line ends, a final newline)."""
    record = {
        "build_options": encode_option_values(BuildOptions()),
        "layered_base_options": encode_option_values(LayeredBaseOptions(hidden_layers=0)),
    }
    return json.dumps(record, indent=JSON_INDENT_SPACES, allow_nan=False) + "\n"


def write_option_defaults_file(parity_data_dir: Path) -> Path:
    """Write the fixture file into parity_data_dir (next to the case folders); returns its path."""
    path = parity_data_dir / OPTION_DEFAULTS_FILE_NAME
    write_fixture_file(path, option_defaults_text().encode("utf-8"))
    return path
