"""Parity fixtures of the C++ assembly (`itb::packing::Assembly` and the structural score, P5.2): what
image_to_bricks/packing/assembly.py (`Assembly`, `score`, `score_drop`, `find_issues`, `to_plates`, `is_footing`) and
`analyse_graph` of image_to_bricks/analysis/stability.py make of the pieces of the golden models and of small scenes.

The golden cases load the final pieces of robot, frog and bear (the output of the stage `optimize_brick_placement`,
L pieces included) and the figure pieces as placement.py packs them before the stand (many loose groups and
single-stud joints: placement_fixtures.py), the latter with the public stock attached where the build has one. Each
golden case then runs a seeded edit script: remove, add, to_plates, grow (into the hollowed-out interior), and
checkpoints that are kept or rolled back; both scores after every step, then the contact graph, the analysis, the
issues, the pieces, the grid and the stock at the end. The scenes show what the golden models may miss: a weak joint
whose two sides are equal (the root is the child's side), a single-stud footing on the base, loose groups, plates
stacked on a brick, a removed piece's slot that stays empty.

Each case of `cpp/tests/parity_data/assembly/cases.json` is in the stage-file form of stage_encoding.py. A final case
names the golden pack and stage (`golden_case`, `stage`); a figure case stores its pieces. Pieces are int32 rows
(x, y, z, width, depth, height, colour, notch); a script is int32 rows (operation, index, then a piece's fields or a
layer or a rectangle, zero-padded). Every value is an integer, so the fixtures are the same on every platform.
make_stage_fixtures.py writes them, so `--check` finds stale ones."""

from collections.abc import Iterator, Sequence
from pathlib import Path
from typing import Any, NamedTuple

import numpy as np
from numpy.typing import NDArray
from parity.layer_packer_fixtures import GOLDEN_MODELS, PLACEMENT_STAGE, PUBLIC_STOCK_NAME, ledger_rows
from parity.placement_fixtures import (
    FixtureRecord,
    figure_options,
    golden_cells,
    pack_figure,
    stage_setting,
    write_records,
)
from parity.stage_encoding import read_fixture_array, read_stage_record

from image_to_bricks.model import PlacedBrick
from image_to_bricks.packing.assembly import Assembly, find_issues, score, score_drop, to_plates
from image_to_bricks.stock import Stock

ASSEMBLY_FOLDER_NAME = "assembly"
ASSEMBLY_FUNCTION = "image_to_bricks.packing.assembly.Assembly, an edit script"
SCRIPT_STEPS = 60  # operations of a golden case's edit script
FINAL_HANG_MINS = (1, 2)  # extra hang_min values of the scores at the end, next to the build's own
REMOVE, ADD, TO_PLATES, GROW, START_LOG, STOP_LOG, ROLLBACK = range(7)  # operation codes of a script row
SCRIPT_COLUMNS = 9  # operation, index, x, y, z, width, depth, height, colour (zero-padded)
KIND_CODES = {"footing": 0, "loose": 1, "weak": 2}  # issue kinds as int (IssueKind of the C++ port)
NO_RESULT = -1  # the result of an operation that returns nothing
# Shares (out of 100) of the operations an edit script draws, in this order: remove, add, to_plates, grow, log.
OPERATION_SHARES = (30, 15, 15, 20, 20)
SEED_OFFSET = 52  # seed of a golden case's script: SEED_OFFSET + its number


class _Scene(NamedTuple):
    """An assembly's inputs: grid shape, pieces, filled cells, fill cells, base layers, hang_min, drop_max."""

    shape: tuple[int, int, int]
    bricks: list[PlacedBrick]
    grid: NDArray[np.bool_] | None
    fill: NDArray[np.bool_] | None
    base_layers: int
    hang_min: int
    drop_max: int


class _Output(NamedTuple):
    """What a case stores: per step (result, score, score_drop), the scores at the end for FINAL_HANG_MINS and the
    build's hang_min, the contact graph, the analysis, the issues, the pieces and the grid at the end."""

    steps: NDArray[np.int64]
    final_scores: NDArray[np.int64]
    contacts: NDArray[np.int32]
    components: NDArray[np.int32]
    live_components: NDArray[np.int32]
    main_component: int
    bridges: NDArray[np.int32]
    issues: NDArray[np.int32]
    issue_extras: NDArray[np.int32]
    pieces: NDArray[np.int32]
    grid: NDArray[np.bool_] | None


def piece_rows(bricks: Sequence[PlacedBrick | None]) -> NDArray[np.int32]:
    """Pieces as rows (x, y, z, width, depth, height, colour, notch); an empty slot as -1 everywhere."""
    rows = [[-1] * 8 if b is None else [b.x, b.y, b.z, b.w, b.d, b.h_plates, b.color, b.notch] for b in bricks]
    return np.asarray(rows, np.int32).reshape(-1, 8)


def _scores(asm: Assembly, hang_min: int, drop_max: int) -> list[int]:
    return [*score(asm, hang_min), *score_drop(asm, hang_min, drop_max)]


def _grow_rect(asm: Assembly, index: int) -> tuple[int, int, int, int] | None:
    """The first rectangle one stud bigger on one side whose extra cells are free fill cells (None if there is none)."""
    if asm.grid is None or asm.fill is None:
        return None
    b = asm.piece(index)
    for x0, y0, w, d in (
        (b.x - 1, b.y, b.w + 1, b.d),
        (b.x, b.y, b.w + 1, b.d),
        (b.x, b.y - 1, b.w, b.d + 1),
        (b.x, b.y, b.w, b.d + 1),
    ):
        if x0 < 0 or y0 < 0 or x0 + w > asm.nx or y0 + d > asm.ny:
            continue
        box = (slice(b.z, b.z + b.h_plates), slice(y0, y0 + d), slice(x0, x0 + w))
        extra = asm.owner[box] != index
        if (asm.fill[box][extra] & ~asm.grid[box][extra]).all():
            return x0, y0, w, d
    return None


class _ScriptRunner:
    """Draws and runs an edit script on an assembly, recording each operation and the scores after it."""

    def __init__(self, asm: Assembly, scene: _Scene, seed: int) -> None:
        self.asm, self.scene = asm, scene
        self.random_state = np.random.RandomState(seed)
        self.removed: list[PlacedBrick] = []
        self.script: list[list[int]] = []
        self.steps: list[list[int]] = []

    def _live(self) -> list[int]:
        return [i for i, b in enumerate(self.asm.bricks) if b is not None]

    def _pick(self, choices: list[int]) -> int:
        return choices[int(self.random_state.randint(0, len(choices)))]

    def _operations(self) -> Iterator[tuple[list[int], int]]:
        """Each drawn operation that can run: its script row and its result."""
        asm = self.asm
        while True:
            kind = int(np.searchsorted(np.cumsum(OPERATION_SHARES), self.random_state.randint(0, 100), side="right"))
            live = self._live()
            if kind == REMOVE and len(live) > 1:
                i = self._pick(live)
                self.removed.append(asm.piece(i))
                asm.remove(i)
                yield [REMOVE, i], NO_RESULT
            elif kind == ADD and self.removed:
                b = self.removed.pop(int(self.random_state.randint(0, len(self.removed))))
                if (asm.owner[b.z : b.z + b.h_plates, b.y : b.y + b.d, b.x : b.x + b.w] < 0).all():
                    yield [ADD, 0, b.x, b.y, b.z, b.w, b.d, b.h_plates, b.color], asm.add(b)
            elif kind == TO_PLATES:
                bricks = [i for i in live if asm.piece(i).h_plates > 1]
                if bricks:
                    i = self._pick(bricks)
                    z = asm.piece(i).z + int(self.random_state.randint(0, asm.piece(i).h_plates))
                    yield [TO_PLATES, i, 0, 0, z], to_plates(asm, i, z)
            elif kind == GROW:
                growable = [(i, rect) for i in live if (rect := _grow_rect(asm, i)) is not None]
                if growable:
                    i, rect = growable[int(self.random_state.randint(0, len(growable)))]
                    yield [GROW, i, rect[0], rect[1], 0, rect[2], rect[3]], asm.grow(i, rect)
            elif kind == len(OPERATION_SHARES) - 1:
                yield self._log_operation(), NO_RESULT

    def _log_operation(self) -> list[int]:
        if self.asm.log is None:
            self.asm.log = []
            return [START_LOG]
        if self.random_state.randint(0, 2):
            self.asm.log = None
            return [STOP_LOG]
        self.asm.rollback()
        self.removed = [b for b in self.removed if b not in [x for x in self.asm.bricks if x is not None]]
        return [ROLLBACK]

    def run(self) -> None:
        operations = self._operations()
        for _ in range(SCRIPT_STEPS):
            row, result = next(operations)
            self.script.append(row + [0] * (SCRIPT_COLUMNS - len(row)))
            self.steps.append([result, *_scores(self.asm, self.scene.hang_min, self.scene.drop_max)])


def _graph_rows(asm: Assembly) -> NDArray[np.int32]:
    rows = [[i, j, studs] for i, contacts in enumerate(asm.adj) for j, studs in contacts.items()]
    return np.asarray(rows, np.int32).reshape(-1, 3)


def _issue_arrays(asm: Assembly, hang_min: int) -> tuple[NDArray[np.int32], NDArray[np.int32]]:
    """Issues as rows (size, kind code, root, extras) and their extras one after the other (a loose group sorted)."""
    _, _, issues = find_issues(asm, hang_min)
    rows = [[issue.size, KIND_CODES[issue.kind], issue.root, len(issue.extra)] for issue in issues]
    extras = [piece for issue in issues for piece in (sorted(issue.extra) if issue.kind == "loose" else issue.extra)]
    return np.asarray(rows, np.int32).reshape(-1, 4), np.asarray(extras, np.int32)


def _output(asm: Assembly, scene: _Scene, steps: list[list[int]]) -> _Output:
    comp, alive, main, bridges = asm.analyse()
    issues, extras = _issue_arrays(asm, scene.hang_min)
    hang_mins = (*FINAL_HANG_MINS, scene.hang_min)
    return _Output(
        np.asarray(steps, np.int64).reshape(-1, 12),
        np.asarray([_scores(asm, hang_min, scene.drop_max) for hang_min in hang_mins], np.int64),
        _graph_rows(asm),
        np.asarray(comp, np.int32),
        np.asarray(list(alive.items()), np.int32).reshape(-1, 2),
        main,
        np.asarray(bridges, np.int32).reshape(-1, 3),
        issues,
        extras,
        piece_rows(asm.bricks),
        None if asm.grid is None else asm.grid.copy(),
    )


def _run_case(scene: _Scene, inputs: dict[str, object], stock: Stock | None, seed: int | None) -> FixtureRecord:
    asm = Assembly(scene.shape, scene.bricks, scene.grid, scene.fill, scene.base_layers)
    asm.stock = stock
    runner = _ScriptRunner(asm, scene, seed if seed is not None else 0)
    if seed is not None:
        runner.run()
        inputs = {**inputs, "script": np.asarray(runner.script, np.int32).reshape(-1, SCRIPT_COLUMNS)}
    after: dict[str, object] = {} if stock is None else {"used": ledger_rows(stock.used)}
    return FixtureRecord(ASSEMBLY_FUNCTION, inputs, after, _output(asm, scene, runner.steps))


def _stage_limits(stage_inputs: dict[str, Any]) -> tuple[int, int]:
    repair = stage_inputs["options"]["repair"]
    return int(repair["tie_min_hanging_pieces"]), int(repair["tie_drop_max_pieces"])


def _golden_cases(golden_dir: Path, public_stock: Stock) -> dict[str, FixtureRecord]:
    cases: dict[str, FixtureRecord] = {}
    for number, model in enumerate(GOLDEN_MODELS):
        folder = golden_dir / model
        cells, stage_inputs = golden_cells(golden_dir, model)
        hang_min, drop_max = _stage_limits(stage_inputs)
        stage_output = read_stage_record(folder, PLACEMENT_STAGE)["output"]
        final_grid = read_fixture_array(folder, stage_output["grid"]).astype(np.bool_)
        final = [PlacedBrick(**brick) for brick in stage_output["bricks"]]
        layers, rows, columns = final_grid.shape
        scene = _Scene((layers, rows, columns), final, final_grid, cells.fill, cells.base_layers, hang_min, drop_max)
        golden: dict[str, object] = {"golden_case": model, "stage": PLACEMENT_STAGE}
        cases[f"{model}_final"] = _run_case(scene, golden, None, SEED_OFFSET + number)
        setting = stage_setting(stage_inputs, public_stock)
        stock = public_stock.fork() if setting.uses_stock else None
        packer, _ = pack_figure(cells, figure_options(setting), stock)
        figure = scene._replace(bricks=list(packer.bricks), grid=cells.grid)
        inputs: dict[str, object] = {**golden, "pieces": piece_rows(packer.bricks)}
        if stock is not None:
            inputs |= {"stock_file": PUBLIC_STOCK_NAME, "used": ledger_rows(stock.used)}
        cases[f"{model}_figure"] = _run_case(figure, inputs, stock, SEED_OFFSET + len(GOLDEN_MODELS) + number)
    return cases


def _plate(at: tuple[int, int, int], w: int, d: int, h: int = 1) -> PlacedBrick:
    """A piece of colour 1 at (x, y, z), w x d studs and h plates high."""
    return PlacedBrick(*at, w, d, h_plates=h, color=1)


def _scenes() -> dict[str, _Scene]:
    """Small hand-made assemblies (shape [z, y, x], no grid unless one is needed)."""
    return {
        # a chain of four pieces whose middle joint (one stud) has two pieces on each side: the root is the child's
        "equal_sides": _Scene(
            (4, 1, 3),
            [_plate((0, 0, 0), 1, 1), _plate((0, 0, 1), 2, 1), _plate((1, 0, 2), 2, 1), _plate((2, 0, 3), 1, 1)],
            None,
            None,
            0,
            1,
            0,
        ),
        # a base of two layers with a gap; a figure piece on one stud of it (over the gap), one on four studs, one
        # on the first, and one floating
        "footings": _Scene(
            (4, 2, 6),
            [
                _plate((0, 0, 0), 6, 2),
                _plate((0, 0, 1), 2, 2),
                _plate((3, 0, 1), 3, 2),
                _plate((1, 0, 2), 2, 1),
                _plate((3, 0, 2), 2, 2),
                _plate((0, 0, 3), 3, 1),
                _plate((5, 1, 3), 1, 1),
            ],
            None,
            None,
            2,
            1,
            1,
        ),
        # two parts of two pieces each: the main part is the first of the largest
        "two_equal_parts": _Scene(
            (2, 1, 3),
            [_plate((0, 0, 0), 1, 1), _plate((0, 0, 1), 1, 1), _plate((2, 0, 0), 1, 1), _plate((2, 0, 1), 1, 1)],
            None,
            None,
            0,
            1,
            1,
        ),
        # a brick with plates stacked on it and a loose pair beside it
        "brick_and_loose_pair": _Scene(
            (5, 2, 5),
            [
                _plate((0, 0, 0), 2, 2, 3),
                _plate((0, 0, 3), 2, 1),
                _plate((0, 1, 3), 1, 1),
                _plate((3, 0, 1), 2, 1),
                _plate((3, 0, 2), 1, 2),
            ],
            None,
            None,
            0,
            1,
            2,
        ),
    }


def _scene_cases() -> dict[str, FixtureRecord]:
    cases: dict[str, FixtureRecord] = {}
    for name, scene in _scenes().items():
        inputs: dict[str, object] = {
            "shape": list(scene.shape),
            "pieces": piece_rows(list(scene.bricks)),
            "base_layers": scene.base_layers,
            "hang_min": scene.hang_min,
            "drop_max": scene.drop_max,
        }
        cases[name] = _run_case(scene, inputs, None, None)
    return cases


def cases(golden_dir: Path, public_stock: Stock) -> dict[str, FixtureRecord]:
    """Every case by name. golden_dir holds the golden packs (robot, frog, bear)."""
    return _golden_cases(golden_dir, public_stock) | _scene_cases()


def write_assembly_fixtures(parity_data_dir: Path, golden_dir: Path, public_stock: Stock) -> Path:
    """Write parity_data_dir/assembly/ (which must not exist yet) from the golden packs in golden_dir; returns that
    folder."""
    return write_records(parity_data_dir / ASSEMBLY_FOLDER_NAME, cases(golden_dir, public_stock))
