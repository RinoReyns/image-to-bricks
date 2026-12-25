#ifndef ITB_PACKING_STRUCTURAL_SCORE_HPP
#define ITB_PACKING_STRUCTURAL_SCORE_HPP

/// @file
/// The structural score and issues of an assembly (`image_to_bricks/packing/assembly.py`): loose groups, single-stud
/// joints that hold many pieces, and single-stud footings on the base; plus the sizes a re-tiling tries and the split
/// of a brick into plates.

#include <compare>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "itb/core/stock_ledger.hpp"
#include "itb/packing/assembly.hpp"

namespace itb::packing {

/// Python's `score`; lower is better, compared field by field in this order (as a Python tuple).
struct StructuralScore {
    std::size_t loose_pieces{0};       ///< Pieces outside the main part.
    std::size_t loose_groups{0};       ///< Parts other than the main one.
    std::size_t weak_joints{0};        ///< Single-stud joints of the main part holding at least hang_min pieces.
    std::size_t weak_joint_pieces{0};  ///< The pieces on the smaller side of those joints, summed.
    std::size_t footings{0};           ///< Single-stud footings on the base.

    /// Compares two scores field by field, in order.
    /// @param left first score.
    /// @param right second score.
    /// @return the order of the first differing field.
    friend auto operator<=>(const StructuralScore& left, const StructuralScore& right) = default;
};

/// Python's `score_drop`: like StructuralScore, but loose groups of at most drop_max pieces do not count as loose
/// (they are removed at the end); their pieces are the last field.
struct DropScore {
    std::size_t loose_pieces{0};       ///< Pieces in loose groups of more than drop_max pieces.
    std::size_t loose_groups{0};       ///< Loose groups of more than drop_max pieces.
    std::size_t weak_joints{0};        ///< As in StructuralScore.
    std::size_t weak_joint_pieces{0};  ///< As in StructuralScore.
    std::size_t footings{0};           ///< As in StructuralScore.
    std::size_t orphan_pieces{0};      ///< Pieces in loose groups of at most drop_max pieces.

    /// Compares two scores field by field, in order.
    /// @param left first score.
    /// @param right second score.
    /// @return the order of the first differing field.
    friend auto operator<=>(const DropScore& left, const DropScore& right) = default;
};

/// The kind of an issue (Python's strings "footing", "loose", "weak").
enum class IssueKind : std::uint8_t {
    FOOTING,  ///< A first figure-layer piece on the base with a single stud.
    LOOSE,    ///< A group not connected to the main part.
    WEAK,     ///< A single-stud joint of the main part.
};

/// One structural problem (Python's `Issue`).
struct Issue {
    std::size_t size;                ///< Pieces affected.
    IssueKind kind;                  ///< What it is.
    std::size_t root;                ///< The loose group's first piece, the weak joint's hanging piece, or the footing.
    std::vector<std::size_t> extra;  ///< The loose group's pieces, the weak joint's (root, partner), or (footing).

    /// Compares two issues field by field.
    /// @param left first issue.
    /// @param right second issue.
    /// @return true when all fields are equal.
    friend bool operator==(const Issue& left, const Issue& right) = default;
};

/// What `find_issues` returns.
struct IssueReport {
    std::vector<std::size_t> component;  ///< The part of every piece slot.
    std::size_t main_component{0};       ///< The main part.
    std::vector<Issue> issues;  ///< Loose groups, then weak joints (bridge order), then footings (index order).
};

/// The limits of score_drop.
struct DropLimits {
    std::size_t hang_min{0};  ///< The smallest hanging side that makes a single-stud joint weak.
    std::size_t drop_max{0};  ///< The largest loose group that will be removed.
};

/// One layer of one piece (to_plates).
struct PieceLayer {
    std::size_t piece{0};  ///< The piece's index.
    int z{0};              ///< A layer of the piece.
};

/// Python's `piece_sizes`: the footprints a re-tiling tries.
/// @param assembly the assembly.
/// @return the standard sizes, plus the larger sizes of the attached stock (sizes_with).
[[nodiscard]] std::vector<Footprint> piece_sizes(const Assembly& assembly);

/// Python's `is_footing`: a live piece of the first figure layer that stands on the base with a single stud.
/// @param assembly the assembly.
/// @param index the piece slot.
/// @return false without a base or for a removed piece.
[[nodiscard]] bool is_footing(const Assembly& assembly, std::size_t index);

/// Python's `score`.
/// @param assembly the assembly; at least one piece is live.
/// @param hang_min the smallest hanging side that makes a single-stud joint weak.
/// @return the score.
[[nodiscard]] StructuralScore score(const Assembly& assembly, std::size_t hang_min);

/// Python's `score_drop`.
/// @param assembly the assembly; at least one piece is live.
/// @param limits hang_min and drop_max.
/// @return the score.
[[nodiscard]] DropScore score_drop(const Assembly& assembly, const DropLimits& limits);

/// Python's `find_issues`: loose groups (root = first piece), single-stud joints of the main part hanging at least
/// hang_min pieces (root = first piece of the smaller side, the child's side on a tie) and single-stud footings.
/// @param assembly the assembly; at least one piece is live.
/// @param hang_min the smallest hanging side that counts.
/// @return parts and issues.
[[nodiscard]] IssueReport find_issues(const Assembly& assembly, std::size_t hang_min);

/// Python's `to_plates`: a piece as a single plate at layer z; a taller piece is replaced by stacked plates.
/// @param assembly the assembly to change.
/// @param target a live piece and one of its layers.
/// @return the index of the plate at that layer (the piece itself when it is a plate).
/// @throws itb::Error when the layer is not a layer of the piece.
std::size_t to_plates(Assembly& assembly, const PieceLayer& target);

}  // namespace itb::packing

#endif  // ITB_PACKING_STRUCTURAL_SCORE_HPP
