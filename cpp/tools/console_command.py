"""Run a command with its output on the console, for the Android and the iOS test runners."""

import subprocess
import sys
from collections.abc import Callable, Sequence


def run_in_console(command: Sequence[str], not_found_error: Callable[[str], Exception]) -> int:
    """Run a command with its output on the console; returns its exit code.

    `not_found_error` makes the exception raised when the program is missing, from the message to show.
    """
    sys.stdout.flush()  # keeps our lines and the command's lines in order in a CI log
    try:
        return subprocess.run(command, check=False).returncode
    except FileNotFoundError as error:
        raise not_found_error(f"'{command[0]}' not found") from error
