#ifndef ITB_ANALYSIS_STABILITY_ROWS_HPP
#define ITB_ANALYSIS_STABILITY_ROWS_HPP

/// @file
/// The connection part of the stability report (`image_to_bricks/analysis/stability.py` `report`): pieces that would
/// fall off, weak joints (a group held to the rest by at most WEAK_STUDS studs) and single-stud footings on the stand,
/// as rows that name a piece. The console text and the CSV file are in instructions/stability_report.hpp.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "itb/analysis/contact_graph.hpp"
#include "itb/core/model.hpp"

namespace itb::analysis {

/// A joint with at most this many studs is weak (Python's `WEAK_STUDS`).
inline constexpr int WEAK_STUDS = 1;

/// Python's `_single_stud_footings`: the pieces of the first figure layer that touch the stand with exactly one stud.
/// @param bricks the pieces.
/// @param contacts their contact graph.
/// @param base_layers the stand's plate layers (0 = no stand: no footing).
/// @return the pieces' indices, in index order.
[[nodiscard]] std::vector<std::size_t> single_stud_footings(const std::vector<PlacedBrick>& bricks,
                                                            const Contacts& contacts, int base_layers);

/// The kind of a report row (Python's first column).
enum class StabilityRowKind : std::uint8_t {
    DISCONNECTED,         ///< "disconnected": a part that is not the largest one
    WEAK_JOINT,           ///< "weak_joint": a group that hangs on at most WEAK_STUDS studs
    SINGLE_STUD_FOOTING,  ///< "single_stud_footing"
};

/// One row of the report (Python's `StabilityRow` before the piece is written out as layer, x, y and colour).
struct StabilityRow {
    StabilityRowKind kind{StabilityRowKind::DISCONNECTED};  ///< what the row is about
    std::size_t piece{0};                                   ///< the piece it is written for
    int studs{0};                                           ///< the studs that hold it (0 for a part that is off)
    std::size_t pieces_affected{0};                         ///< the pieces of the part or of the hanging group

    /// Compares two rows field by field.
    /// @param left first row.
    /// @param right second row.
    /// @return true when all fields are equal.
    friend bool operator==(const StabilityRow& left, const StabilityRow& right) = default;
};

/// The counts and rows of the report.
struct StabilityRows {
    std::size_t components{0};            ///< connected parts
    std::size_t disconnected_pieces{0};   ///< pieces outside the largest part
    std::size_t weak_joints{0};           ///< weak joints
    std::size_t single_stud_footings{0};  ///< single-stud footings
    std::size_t stud_contacts{0};         ///< pairs of pieces stacked on each other (Python's "stud contacts")
    std::vector<StabilityRow> rows;       ///< the parts off (most pieces first), the weak joints, then the footings
};

/// The connection rows of Python's `report`. The largest part is the first with the most pieces; a weak joint's
/// hanging group is the smaller side of its bridge (the piece's side when equal), written for the piece it hangs on;
/// weak joints are listed by hanging pieces, most first, else in bridge order.
/// @param model the model; it has at least one piece.
/// @return counts and rows.
/// @throws itb::Error for a model without pieces (Python fails too) or with a piece outside the grid.
[[nodiscard]] StabilityRows stability_rows(const LegoModel& model);

}  // namespace itb::analysis

#endif  // ITB_ANALYSIS_STABILITY_ROWS_HPP
