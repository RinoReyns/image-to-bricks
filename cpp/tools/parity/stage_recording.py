"""Recording wrappers: while they are patched in, every call of a pipeline function writes its inputs and outputs as
one stage fixture. The wrapped function runs unchanged; the Python package is not modified on disk."""

import contextlib
import functools
import importlib
import inspect
from collections import Counter
from collections.abc import Callable, Iterator, Sequence
from types import ModuleType

from parity.stage_encoding import FixtureEncoder

type Target = tuple[str, str]  # (module name, function name): the name the caller looks the function up by


class StageRecorder:
    """Records calls into one FixtureEncoder. Stage files are named after the function; the second call of a function
    is <name>_2, and so on. The output of a function named in outputs_left_out is written as null."""

    def __init__(self, encoder: FixtureEncoder, outputs_left_out: frozenset[str] = frozenset()) -> None:
        self.encoder = encoder
        self.outputs_left_out = outputs_left_out
        self._call_count_by_name: Counter[str] = Counter()

    def wrap[**P, R](self, function: Callable[P, R]) -> Callable[P, R]:
        """function, recording every call: "inputs" (all parameters, defaults included, as they were before the call),
        "inputs_after" (only the parameters the call changed in place) and "output"."""
        signature = inspect.signature(function)

        @functools.wraps(function)
        def recording_function(*args: P.args, **kwargs: P.kwargs) -> R:
            bound = signature.bind(*args, **kwargs)
            bound.apply_defaults()
            stage_name = self._next_stage_name(function.__name__)
            inputs = self._encode_each(bound.arguments, f"{stage_name}.in")
            output = function(*args, **kwargs)
            inputs_after = self._encode_each(bound.arguments, f"{stage_name}.after")
            changed = {name: value for name, value in inputs_after.items() if value != inputs[name]}
            record = {
                "function": f"{function.__module__}.{function.__qualname__}",
                "inputs": inputs,
                "inputs_after": changed,
                "output": None
                if function.__name__ in self.outputs_left_out
                else self.encoder.encode(output, f"{stage_name}.out"),
            }
            self.encoder.write_stage(stage_name, record)
            return output

        return recording_function

    @contextlib.contextmanager
    def patched(self, targets: Sequence[Target]) -> Iterator[None]:
        """Replace every target function by its recording wrapper, and put the originals back afterwards."""
        originals: list[tuple[ModuleType, str, Callable[..., object]]] = []
        try:
            for module_name, function_name in targets:
                module = importlib.import_module(module_name)
                original = getattr(module, function_name)
                originals.append((module, function_name, original))
                setattr(module, function_name, self.wrap(original))
            yield
        finally:
            for module, function_name, original in originals:
                setattr(module, function_name, original)

    def _next_stage_name(self, function_name: str) -> str:
        self._call_count_by_name[function_name] += 1
        call_number = self._call_count_by_name[function_name]
        return function_name if call_number == 1 else f"{function_name}_{call_number}"

    def _encode_each(self, value_by_name: dict[str, object], array_path: str) -> dict[str, object]:
        return {name: self.encoder.encode(value, f"{array_path}.{name}") for name, value in value_by_name.items()}
