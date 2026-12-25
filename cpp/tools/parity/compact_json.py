"""JSON text with short lists and objects on one line (the writer of the cases in cases.json, fixture_pack.py).

`json.dumps(indent=1)` puts every number of a shape on a line of its own, so a golden pack has tens of thousands of
lines. Here a list of numbers is one line, and an object or list that fits in INLINE_MAX_CHARS is one line too (a
brick, an array entry); anything longer has one member per line. The text parses to the same value as `json.dumps`.
"""

import json

INLINE_MAX_CHARS = 120  # the longest object or list of lists that stays on one line
INDENT_SPACES = 1  # the indentation of one nesting level
_ITEM_SEPARATORS = (", ", ": ")
_NESTED_TYPES = (dict, list)


def _one_line(value: object) -> str:
    return json.dumps(value, separators=_ITEM_SEPARATORS, allow_nan=False)


def _is_list_of_scalars(value: object) -> bool:
    return isinstance(value, list) and not any(isinstance(item, _NESTED_TYPES) for item in value)


def _stays_on_one_line(value: object) -> bool:
    """Whether value is written on one line: a list of scalars always, a nested value when it is short."""
    if not isinstance(value, _NESTED_TYPES):
        return True
    return _is_list_of_scalars(value) or len(_one_line(value)) <= INLINE_MAX_CHARS


def _expanded_object(members: dict[str, object], depth: int) -> str:
    inner = _indent(depth + 1)
    lines = [f"{inner}{json.dumps(key)}: {compact_json_text(item, depth + 1)}" for key, item in members.items()]
    return "{\n" + ",\n".join(lines) + f"\n{_indent(depth)}}}"


def _expanded_list(items: list[object], depth: int) -> str:
    inner = _indent(depth + 1)
    lines = [f"{inner}{compact_json_text(item, depth + 1)}" for item in items]
    return "[\n" + ",\n".join(lines) + f"\n{_indent(depth)}]"


def _indent(depth: int) -> str:
    return " " * (INDENT_SPACES * depth)


def compact_json_text(value: object, depth: int = 0) -> str:
    """The JSON text of value at nesting depth (ValueError for NaN and infinity); members of a long value one per line.

    value: what json.dumps accepts, with string keys only.
    depth: how deep the value sits in the document; the lines of its members are indented by it.
    """
    if _stays_on_one_line(value):
        return _one_line(value)
    if isinstance(value, dict):
        return _expanded_object(value, depth)
    if isinstance(value, list):
        return _expanded_list(value, depth)
    raise TypeError(f"not a JSON object or list: {type(value).__name__}")
