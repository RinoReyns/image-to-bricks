#include "itb/packing/tie_repair.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <ranges>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

#include "itb/core/consts.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/options.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"
#include "itb/numeric/python_set.hpp"
#include "itb/packing/assembly.hpp"
#include "itb/packing/cleanup.hpp"
#include "itb/packing/joint_retile.hpp"
#include "itb/packing/structural_score.hpp"
#include "tie_candidates.hpp"

namespace itb::packing {
namespace {

/// The height of a plate, in plates.
constexpr int PLATE_HEIGHT_PLATES = 1;
/// Candidate repairs tried per issue (`MAX_TRIES`).
constexpr std::size_t MAX_TRIES = 60;
/// Safety cap on accepted fixes per phase (`MAX_FIXES`).
constexpr std::size_t MAX_FIXES = 1000;

/// Where an issue's root piece is, with its kind (Python's `failure_key` of `run_phase`).
using FailureKey = std::tuple<IssueKind, int, int, int>;

/// A repair that was kept: the visible cells it recoloured and its kind.
struct KeptRepair {
    std::int64_t recoloured{0};        ///< Visible cells recoloured.
    RepairKind kind{RepairKind::TIE};  ///< Tie or growth.
};

/// One tie-repair phase (Python's `_TieJob`).
struct TieJob {
    Assembly* assembly;                   ///< The assembly changed.
    const Grid3D<std::uint8_t>* visible;  ///< Visible cells; nullptr = all.
    int max_recolour;                     ///< Visible cells a tie may recolour.
    std::size_t hang_min;                 ///< The smallest hanging side that makes a single-stud joint weak.
};

/// The non-negative value of an option as a count.
/// @param value the option.
/// @return max(0, value).
std::size_t count_of(int value) {
    return static_cast<std::size_t>(std::max(0, value));
}

/// The owned pieces in use.
/// @param assembly the assembly.
/// @return 0 without a stock.
std::int64_t owned_in_use(const Assembly& assembly) {
    return assembly.stock() == nullptr ? 0 : owned_used(*assembly.stock());
}

/// The candidates of one problem, ranked (Python's `fix_one` before the tries).
/// @param job the phase.
/// @param problem the issue.
/// @return the candidates, stable-sorted by rank.
std::vector<TieCandidate> ranked_candidates(const TieJob& job, const TieProblem& problem) {
    std::vector<TieCandidate> candidates = tie_candidates(problem, job.visible, job.max_recolour);
    if (job.assembly->fill().has_value()) {
        std::ranges::move(grow_candidates(problem), std::back_inserter(candidates));
    }
    std::ranges::stable_sort(
        candidates, [](const TieCandidate& left, const TieCandidate& right) { return left.rank < right.rank; });
    return candidates;
}

/// One pass of fix_one over the candidates.
struct TryPass {
    StructuralScore base;          ///< The score to beat.
    std::int64_t owned_before{0};  ///< The owned pieces in use before.
    bool is_strict{false};         ///< Whether a repair must keep every owned piece in use.
};

/// Tries candidates in order; the first that beats the score (and, when strict, keeps the owned pieces) is kept.
/// @param job the phase.
/// @param candidates the candidates, at most MAX_TRIES.
/// @param pass the score to beat and the owned pieces.
/// @return the kept repair, or nothing.
std::optional<KeptRepair> try_pass(const TieJob& job, const std::vector<TieCandidate>& candidates,
                                   const TryPass& pass) {
    Assembly& assembly = *job.assembly;
    for (const TieCandidate& candidate : candidates) {
        assembly.start_log();
        const std::int64_t recoloured = apply_candidate(assembly, candidate);
        const bool keeps_owned = assembly.stock() == nullptr || owned_in_use(assembly) >= pass.owned_before;
        if (score(assembly, job.hang_min) < pass.base && (!pass.is_strict || keeps_owned)) {
            assembly.stop_log();
            return KeptRepair{.recoloured = recoloured, .kind = candidate.kind};
        }
        assembly.rollback();
    }
    return std::nullopt;
}

/// Python's `_TieJob.fix_one`: tries the best candidates; with a stock, first only those that keep every owned piece
/// in use. The first that improves the score is kept.
/// @param job the phase.
/// @param problem the issue.
/// @param base the score to beat.
/// @return the kept repair, or nothing.
std::optional<KeptRepair> fix_one(const TieJob& job, const TieProblem& problem, const StructuralScore& base) {
    std::vector<TieCandidate> candidates = ranked_candidates(job, problem);
    candidates.resize(std::min(candidates.size(), MAX_TRIES));
    TryPass pass{
        .base = base,
        .owned_before = owned_in_use(*job.assembly),
        .is_strict = job.assembly->stock() != nullptr,
    };
    std::optional<KeptRepair> kept = try_pass(job, candidates, pass);
    if (!kept.has_value() && pass.is_strict) {
        pass.is_strict = false;
        kept = try_pass(job, candidates, pass);
    }
    return kept;
}

/// Python's `failure_key` of `run_phase`.
/// @param assembly the assembly.
/// @param issue the issue.
/// @return its kind and the place of its root.
FailureKey failure_key(const Assembly& assembly, const Issue& issue) {
    const PlacedBrick& root = assembly.piece(issue.root);
    return {issue.kind, root.x, root.y, root.z};
}

/// The hanging side of an issue (Python's `hanging` of `run_phase`): a loose group's pieces (`set(frozenset(...))`),
/// the footing, or the pieces beyond a weak joint.
/// @param assembly the assembly.
/// @param issue the issue.
/// @return the pieces, as a CPython set.
numeric::PythonSet<std::int64_t> hanging_of(const Assembly& assembly, const Issue& issue) {
    if (issue.kind == IssueKind::WEAK) {
        return hanging_side(assembly, issue.extra.at(0), issue.extra.at(1));
    }
    numeric::PythonSet<std::int64_t> pieces;
    if (issue.kind == IssueKind::FOOTING) {
        pieces.add(static_cast<std::int64_t>(issue.root));
        return pieces;
    }
    for (const std::size_t piece : issue.extra) {
        pieces.add(static_cast<std::int64_t>(piece));
    }
    return numeric::PythonSet<std::int64_t>::copy_of(pieces);
}

/// The biggest issue that did not fail since the last change.
/// @param assembly the assembly.
/// @param report the issues.
/// @param failed the failure keys.
/// @return the issue, or nothing.
std::optional<Issue> biggest_open_issue(const Assembly& assembly, const IssueReport& report,
                                        const std::set<FailureKey>& failed) {
    std::vector<Issue> issues;
    for (const Issue& issue : report.issues) {
        if (!failed.contains(failure_key(assembly, issue))) {
            issues.push_back(issue);
        }
    }
    if (issues.empty()) {
        return std::nullopt;
    }
    std::ranges::stable_sort(issues, [](const Issue& left, const Issue& right) { return left.size > right.size; });
    return issues.front();
}

/// Python's `_TieJob.run_phase`: fixes the biggest issue first until none can be fixed (at most MAX_FIXES).
/// @param job the phase.
/// @param counts the ties, growths and recoloured cells are added here.
void run_phase(const TieJob& job, RepairCounts& counts) {
    const Assembly& assembly = *job.assembly;
    std::set<FailureKey> failed;
    for (std::size_t fix = 0; fix < MAX_FIXES; ++fix) {
        IssueReport report = find_issues(assembly, job.hang_min);
        const std::optional<Issue> issue = biggest_open_issue(assembly, report, failed);
        if (!issue.has_value()) {
            break;
        }
        const TieProblem problem{
            .assembly = &assembly,
            .hanging = hanging_of(assembly, *issue),
            .kind = issue->kind,
            .root = issue->root,
            .component = std::move(report.component),
            .main_component = report.main_component,
        };
        const std::optional<KeptRepair> kept = fix_one(job, problem, score(assembly, job.hang_min));
        if (!kept.has_value()) {
            failed.insert(failure_key(assembly, *issue));
            continue;
        }
        ++(kept->kind == RepairKind::TIE ? counts.ties : counts.grown);
        counts.recoloured += kept->recoloured;
        failed.clear();
    }
}

/// Notes the end of every phase with the counts so far and its time (Python's `_Progress`).
class PhaseRecorder {
public:
    /// Starts the clock.
    /// @param result the result whose counts are noted and whose phase ends are added.
    explicit PhaseRecorder(RepairResult& result) : result_(&result), start_(std::chrono::steady_clock::now()) {}

    /// @return the counts of the phases so far.
    [[nodiscard]] RepairCounts& counts() noexcept {
        return result_->counts;
    }

    /// Notes the end of a phase and restarts the clock.
    /// @param phase the phase.
    void end_phase(RepairPhase phase) {
        const auto now = std::chrono::steady_clock::now();
        const std::chrono::duration<double> elapsed = now - start_;
        result_->phase_ends.push_back({.phase = phase, .counts_so_far = result_->counts, .seconds = elapsed.count()});
        start_ = now;
    }

private:
    RepairResult* result_;                         ///< The result.
    std::chrono::steady_clock::time_point start_;  ///< When the running phase started.
};

/// Python's `_run_tie_phases`: ties without recolouring and growth, ties that recolour, then re-tiling around the
/// joints left.
/// @param assembly the assembly.
/// @param target the visible cells and the retile box.
/// @param options the repair options.
/// @param recorder the counts of every phase and the phase ends.
void run_tie_phases(Assembly& assembly, const RepairTarget& target, const RepairOptions& options,
                    PhaseRecorder& recorder) {
    const Grid3D<std::uint8_t>* visible = target.visible.has_value() ? &*target.visible : nullptr;
    const std::size_t hang_min = count_of(options.tie_min_hanging_pieces);
    run_phase({.assembly = &assembly, .visible = visible, .max_recolour = 0, .hang_min = hang_min}, recorder.counts());
    recorder.end_phase(RepairPhase::TIES);
    if (options.tie_max_recoloured_cells > 0) {
        run_phase(
            {
                .assembly = &assembly,
                .visible = visible,
                .max_recolour = options.tie_max_recoloured_cells,
                .hang_min = hang_min,
            },
            recorder.counts());
        recorder.end_phase(RepairPhase::RECOLOURING_TIES);
    }
    if (options.retile) {
        const std::size_t drop_max = count_of(std::min(options.retile_drop_max_pieces, options.tie_drop_max_pieces));
        RetileJob job(
            assembly, visible,
            {.recolour_budget = options.tie_max_recoloured_cells, .hang_min = hang_min, .drop_max = drop_max});
        job.run(target.retile_box, std::max(1, options.retile_reach_studs), recorder.counts());
        recorder.end_phase(RepairPhase::RETILING);
    }
}

/// Removes a group's pieces.
/// @param assembly the assembly.
/// @param group the group.
/// @param dropped the removed pieces so far; the group's are added in order.
void drop_group(Assembly& assembly, const LooseGroup& group, std::vector<PlacedBrick>& dropped) {
    for (const std::size_t piece : group.pieces) {
        dropped.push_back(assembly.piece(piece));
        assembly.remove(piece);
    }
}

/// Python's `_drop_loose_groups`: removes the loose groups of at most drop_max pieces.
/// @param assembly the assembly.
/// @param drop_max the largest group removed; 0 or less removes none.
/// @return the removed pieces, in removal order.
std::vector<PlacedBrick> drop_loose_groups(Assembly& assembly, int drop_max) {
    std::vector<PlacedBrick> dropped;
    if (drop_max <= 0) {
        return dropped;
    }
    const AssemblyAnalysis analysis = assembly.analyse();
    for (const LooseGroup& group : assembly.loose_groups(analysis)) {
        if (group.pieces.size() <= count_of(drop_max)) {
            drop_group(assembly, group, dropped);
        }
    }
    return dropped;
}

/// The two plates stacked right on a plate with its footprint and colour, if both exist.
/// @param assembly the assembly.
/// @param plate the bottom plate.
/// @return the plates at z + 1 and z + 2, or nothing.
std::optional<std::array<std::size_t, 2>> equal_plates_above(const Assembly& assembly, const PlacedBrick& plate) {
    std::array<std::size_t, 2> above{};
    for (std::size_t step = 1; step <= above.size(); ++step) {
        const std::int32_t owner = assembly.owner_at({
            .z = static_cast<std::size_t>(plate.z) + step,
            .y = static_cast<std::size_t>(plate.y),
            .x = static_cast<std::size_t>(plate.x),
        });
        if (owner == NO_OWNER) {
            return std::nullopt;
        }
        const PlacedBrick& piece = assembly.piece(static_cast<std::size_t>(owner));
        if (std::tie(piece.h_plates, piece.x, piece.y, piece.w, piece.d, piece.colour) !=
            std::tie(PLATE_HEIGHT_PLATES, plate.x, plate.y, plate.w, plate.d, plate.colour)) {
            return std::nullopt;
        }
        above.at(step - 1) = static_cast<std::size_t>(owner);
    }
    return above;
}

/// The ledger's preference of a merge: more owned pieces in use, then fewer to buy.
/// @param stock the stock.
/// @return (owned in use, -need).
std::pair<std::int64_t, std::int64_t> merge_rank(const Stock& stock) {
    return {owned_used(stock), -need_total(stock)};
}

/// Python's `_remerge`: three identical stacked plates become one brick when the ledger prefers it.
/// @param assembly the assembly, with a stock.
/// @return the merges.
int remerge(Assembly& assembly) {
    const Stock& stock = *assembly.stock();
    const auto layers = static_cast<int>(assembly.shape().layers);
    int merged = 0;
    const std::size_t slots = assembly.bricks().size();
    for (std::size_t index = 0; index < slots; ++index) {
        const std::optional<PlacedBrick> plate = assembly.bricks().at(index);
        if (!plate.has_value() || plate->h_plates != PLATE_HEIGHT_PLATES || plate->z + 2 >= layers) {
            continue;
        }
        const std::optional<std::array<std::size_t, 2>> above = equal_plates_above(assembly, *plate);
        if (!above.has_value()) {
            continue;
        }
        const auto before = merge_rank(stock);
        assembly.start_log();
        for (const std::size_t piece : {index, above->at(0), above->at(1)}) {
            assembly.remove(piece);
        }
        PlacedBrick brick = *plate;
        brick.h_plates = BRICK_HEIGHT_PLATES;
        assembly.add(brick);
        if (merge_rank(stock) > before) {
            assembly.stop_log();
            ++merged;
        } else {
            assembly.rollback();
        }
    }
    return merged;
}

/// Empties a piece's cells.
/// @param cells [z, y, x] cells in C order.
/// @param shape their shape.
/// @param piece the piece.
void clear_piece(std::vector<std::uint8_t>& cells, const GridShape& shape, const PlacedBrick& piece) {
    for (int z = piece.z; z < piece.z + piece.h_plates; ++z) {
        for (const Stud& stud : footprint_studs({.x = piece.x, .y = piece.y, .width = piece.w, .depth = piece.d})) {
            cells.at(ravel_index(grid_cell(z, stud.y, stud.x), shape)) = 0;
        }
    }
}

/// The model's filled cells after repair: the assembly's (with grown cells), without the dropped pieces' cells.
/// @param assembly the assembly.
/// @param dropped the removed pieces.
/// @return the grid.
Grid3D<std::uint8_t> repaired_grid(const Assembly& assembly, const std::vector<PlacedBrick>& dropped) {
    const GridShape& shape = assembly.shape();
    const std::optional<Grid3D<std::uint8_t>> grid = assembly.grid();
    if (!grid.has_value()) {
        throw Error("the assembly of a repair has no grid");
    }
    std::vector<std::uint8_t> cells(grid->values().begin(), grid->values().end());
    for (const PlacedBrick& piece : dropped) {
        clear_piece(cells, shape, piece);
    }
    return {shape, std::move(cells)};
}

/// The live pieces in slot order.
/// @param assembly the assembly.
/// @return the pieces.
std::vector<PlacedBrick> live_pieces(const Assembly& assembly) {
    std::vector<PlacedBrick> pieces;
    for (const std::optional<PlacedBrick>& slot : assembly.bricks()) {
        if (slot.has_value()) {
            pieces.push_back(*slot);
        }
    }
    return pieces;
}

/// The 1x1 pieces and all pieces of an assembly (Python's `_count_pieces` of cleanup.py).
/// @param assembly the assembly.
/// @return (1x1 pieces, pieces).
std::pair<std::size_t, std::size_t> count_single_studs_and_pieces(const Assembly& assembly) {
    const std::vector<PlacedBrick> pieces = live_pieces(assembly);
    const auto single_studs = static_cast<std::size_t>(
        std::ranges::count_if(pieces, [](const PlacedBrick& piece) { return piece.w == 1 && piece.d == 1; }));
    return {single_studs, pieces.size()};
}

/// The 1x1 clean-up with the counts Python prints around it.
/// @param assembly the assembly.
/// @param hang_min the smallest hanging side that makes a single-stud joint weak.
/// @param options the repair options (the clean-up's allowance).
/// @return the counts.
CleanupCounts run_cleanup(Assembly& assembly, std::size_t hang_min, const RepairOptions& options) {
    const auto [single_before, pieces_before] = count_single_studs_and_pieces(assembly);
    const std::size_t groups =
        cleanup(assembly, hang_min, {.stacks = options.cleanup_extra_stacks, .seams = options.cleanup_extra_seams});
    const auto [single_after, pieces_after] = count_single_studs_and_pieces(assembly);
    return {
        .groups_retiled = groups,
        .single_studs_before = single_before,
        .single_studs_after = single_after,
        .pieces_before = pieces_before,
        .pieces_after = pieces_after,
    };
}

/// Python's issue list of the VERDICT: the issues left, most pieces first (a stable sort), at most TOP_ISSUES_SHOWN.
/// @param assembly the assembly after repair.
/// @param hang_min the smallest hanging side that makes a single-stud joint weak.
/// @return the issues with their root pieces.
std::vector<ReportedIssue> biggest_issues(const Assembly& assembly, std::size_t hang_min) {
    std::vector<Issue> issues = find_issues(assembly, hang_min).issues;
    std::ranges::stable_sort(issues, [](const Issue& left, const Issue& right) { return left.size > right.size; });
    std::vector<ReportedIssue> reported;
    for (const Issue& issue : issues | std::views::take(TOP_ISSUES_SHOWN)) {
        reported.push_back({.kind = issue.kind, .size = issue.size, .root = assembly.piece(issue.root)});
    }
    return reported;
}

/// Whether nothing is left that the VERDICT names (no loose piece, weak joint or footing).
/// @param after the score after repair.
/// @return true for a sound model.
bool is_sound(const StructuralScore& after) {
    return after.loose_pieces == 0 && after.weak_joints == 0 && after.footings == 0;
}

/// The result before repair: the grid and the score of the assembly, nothing done yet.
/// @param target the cells.
/// @param assembly the assembly before repair.
/// @param hang_min the smallest hanging side that makes a single-stud joint weak.
/// @param has_stock whether a stock ledger follows the repair.
/// @return the result.
RepairResult start_result(const RepairTarget& target, const Assembly& assembly, std::size_t hang_min, bool has_stock) {
    return {
        .bricks = {},
        .grid = target.grid,
        .counts = {},
        .dropped = {},
        .merged = 0,
        .before = score(assembly, hang_min),
        .after = {},
        .phase_ends = {},
        .has_stock = has_stock,
        .cleanup = std::nullopt,
        .biggest_issues = {},
    };
}

/// Fills in what the repair left: the grid without the dropped pieces, the score, the issues of the VERDICT and the
/// pieces.
/// @param assembly the assembly after repair.
/// @param hang_min the smallest hanging side that makes a single-stud joint weak.
/// @param result the result; its dropped pieces are set.
void finish_result(const Assembly& assembly, std::size_t hang_min, RepairResult& result) {
    result.grid = repaired_grid(assembly, result.dropped);
    result.after = score(assembly, hang_min);
    if (!is_sound(result.after)) {
        result.biggest_issues = biggest_issues(assembly, hang_min);
    }
    result.bricks = live_pieces(assembly);
}

}  // namespace

RepairResult repair(const RepairTarget& target, const std::vector<PlacedBrick>& bricks, const RepairOptions& options,
                    Stock* stock) {
    Assembly assembly(target.grid.shape(), bricks, {.grid = target.grid, .fill = target.fill}, target.base_layers);
    if (stock != nullptr) {
        assembly.attach_stock(*stock);
    }
    const std::size_t hang_min = count_of(options.tie_min_hanging_pieces);
    RepairResult result = start_result(target, assembly, hang_min, stock != nullptr);
    PhaseRecorder recorder(result);
    if (options.tie_repair) {
        run_tie_phases(assembly, target, options, recorder);
    }
    result.dropped = drop_loose_groups(assembly, options.tie_repair ? options.tie_drop_max_pieces : 0);
    if (options.cleanup_small) {
        result.cleanup = run_cleanup(assembly, hang_min, options);
        recorder.end_phase(RepairPhase::CLEANUP);
    }
    result.merged = stock != nullptr ? remerge(assembly) : 0;
    finish_result(assembly, hang_min, result);
    return result;
}

}  // namespace itb::packing
