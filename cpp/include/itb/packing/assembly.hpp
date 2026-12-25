#ifndef ITB_PACKING_ASSEMBLY_HPP
#define ITB_PACKING_ASSEMBLY_HPP

/// @file
/// The editable piece model of `image_to_bricks/packing/assembly.py` that tie repair and the clean-up work on: the
/// pieces, the owner grid (which piece fills each cell) and the stud-contact graph, with cheap add / remove / grow and
/// a rollback to a checkpoint. The structural score and issues are in structural_score.hpp.

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <variant>
#include <vector>

#include "itb/analysis/contact_graph.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/stock.hpp"

namespace itb::packing {

/// A rectangle of studs a piece grows to (Python's `rect` of `Assembly.grow`: x0, y0, w, d).
struct GrowRect {
    int x;      ///< First column.
    int y;      ///< First row.
    int width;  ///< Columns, along x.
    int depth;  ///< Rows, along y.
};

/// The cells of an assembly: the filled cells and the cells pieces may grow into.
struct AssemblyCells {
    std::optional<Grid3D<std::uint8_t>> grid{std::nullopt};  ///< [z, y, x] filled cells, copied; needed by grow.
    std::optional<Grid3D<std::uint8_t>> fill{std::nullopt};  ///< [z, y, x] cells hollowing removed, or nothing.
};

/// The connected parts of an assembly (Python's `Assembly.analyse`).
struct AssemblyAnalysis {
    std::vector<std::size_t> component;                    ///< The part of every piece slot (a removed one is alone).
    std::vector<analysis::ComponentSize> live_components;  ///< The parts whose number is a live piece, by number.
    std::size_t main_component{0};                         ///< The largest live part (the first of equal ones).
    std::vector<analysis::Bridge> bridges;                 ///< The bridges of the contact graph.
};

/// A connected part other than the main one.
struct LooseGroup {
    std::size_t component;            ///< The part's number.
    std::vector<std::size_t> pieces;  ///< Its live pieces, in index order.
};

/// Pieces + owner grid + stud-contact graph with cheap add / remove / rollback (Python's `Assembly`). A removed piece
/// leaves an empty slot, so the indices of the others stay valid. With a stock attached, every added piece is counted
/// as used and every removed one as no longer used.
class Assembly {
public:
    /// The assembly of pieces in a grid; no stock is attached and nothing is logged.
    /// @param shape the grid's size [z, y, x].
    /// @param bricks the pieces, placed in order; each must lie inside the grid.
    /// @param cells the filled cells and the cells pieces may grow into; each grid of the shape.
    /// @param base_layers the stand's plate layers at the bottom (0 = no base).
    /// @throws itb::Error when a piece lies outside the grid or a grid has another shape.
    Assembly(const GridShape& shape, const std::vector<PlacedBrick>& bricks, AssemblyCells cells, int base_layers);

    /// Attaches the ledger kept in step with the pieces (Python sets `asm.stock` after loading); the pieces placed so
    /// far are not counted. The stock must outlive the assembly.
    /// @param stock the stock.
    void attach_stock(Stock& stock) noexcept;

    /// The attached stock.
    /// @return the stock, or nullptr without one.
    [[nodiscard]] Stock* stock() const noexcept;

    /// The grid's size.
    /// @return [z, y, x].
    [[nodiscard]] const GridShape& shape() const noexcept;

    /// The stand's plate layers.
    /// @return 0 without a base.
    [[nodiscard]] int base_layers() const noexcept;

    /// Every piece slot, a removed piece as nothing.
    /// @return the slots by index.
    [[nodiscard]] const std::vector<std::optional<PlacedBrick>>& bricks() const noexcept;

    /// A live piece.
    /// @param index its index.
    /// @return the piece.
    /// @throws itb::Error when the piece was removed or the index is past the slots.
    [[nodiscard]] const PlacedBrick& piece(std::size_t index) const;

    /// The contact graph: for each slot the pieces it shares studs with, in Python's dict order.
    /// @return the graph.
    [[nodiscard]] const analysis::Contacts& contacts() const noexcept;

    /// The piece in a cell.
    /// @param cell a cell inside the grid.
    /// @return its index, or -1 for none.
    /// @throws itb::Error when the cell is outside the grid.
    [[nodiscard]] std::int32_t owner_at(const GridIndex& cell) const;

    /// The filled cells, changed by grow.
    /// @return the grid, or nothing when the assembly has none.
    [[nodiscard]] std::optional<Grid3D<std::uint8_t>> grid() const;

    /// Whether a cell is filled (Python's `asm.grid[z, y, x]`); grow fills cells.
    /// @param cell a cell inside the grid.
    /// @return true when it is filled.
    /// @throws itb::Error without a grid, or when the cell is outside it.
    [[nodiscard]] bool is_filled(const GridIndex& cell) const;

    /// The cells pieces may grow into.
    /// @return the grid, or nothing.
    [[nodiscard]] const std::optional<Grid3D<std::uint8_t>>& fill() const noexcept;

    /// Places a piece: it takes its cells and contacts, the stock counts it, the log records it.
    /// @param brick the piece; inside the grid.
    /// @return its index, the next slot.
    /// @throws itb::Error when the piece lies outside the grid, or is an L piece while a stock is attached (the L-piece
    /// ledger comes with P5.5).
    std::size_t add(const PlacedBrick& brick);

    /// Removes a live piece: its slot becomes empty, its cells free, the stock gets it back, the log records it.
    /// @param index the piece.
    /// @throws itb::Error when the piece was already removed.
    void remove(std::size_t index);

    /// Replaces a piece by a bigger rectangle in the same layer, height and colour; the cells that were not filled
    /// become filled (they should be free fill cells).
    /// @param index the piece.
    /// @param rect the new rectangle.
    /// @return the new piece's index.
    /// @throws itb::Error without a grid, or when the piece was removed or the rectangle lies outside the grid.
    std::size_t grow(std::size_t index, const GrowRect& rect);

    /// Starts recording changes (Python's `asm.log = []`); an earlier record is dropped.
    void start_log();

    /// Stops recording and keeps the changes (Python's `asm.log = None`).
    void stop_log() noexcept;

    /// Whether changes are recorded.
    /// @return true between start_log and stop_log or rollback.
    [[nodiscard]] bool is_logging() const noexcept;

    /// Undoes every change since start_log, newest first, and stops recording.
    /// @throws itb::Error when nothing is recorded.
    void rollback();

    /// The connected parts and bridges of the contact graph.
    /// @return the analysis.
    /// @throws itb::Error when no piece is live.
    [[nodiscard]] AssemblyAnalysis analyse() const;

    /// Every part except the main one with its live pieces, in the order of each part's first piece.
    /// @param analysis an analysis of this assembly.
    /// @return the groups.
    [[nodiscard]] std::vector<LooseGroup> loose_groups(const AssemblyAnalysis& analysis) const;

private:
    /// A piece added since the checkpoint.
    struct Added {
        std::size_t index{0};  ///< Its slot, the last one when undone.
    };
    /// A piece removed since the checkpoint.
    struct Removed {
        std::size_t index{0};  ///< Its slot.
        PlacedBrick brick;     ///< The piece.
    };
    /// Cells grow filled since the checkpoint.
    struct Filled {
        std::vector<std::size_t> cells;  ///< The cells' places in the grid, C order.
    };
    /// One recorded change.
    using LogEntry = std::variant<Added, Removed, Filled>;

    /// Checks that a piece lies inside the grid.
    /// @param brick the piece.
    /// @throws itb::Error when it does not.
    void check_inside(const PlacedBrick& brick) const;

    /// Writes an owner into the cells of a piece's box.
    /// @param brick the piece.
    /// @param owner the index to write, or -1.
    void set_owner(const PlacedBrick& brick, std::int32_t owner);

    /// The studs a piece's footprint shares with each piece in one layer (Python's `np.unique` of the owners there).
    /// @param brick the piece.
    /// @param z the layer; outside the grid gives none.
    /// @return the studs by piece index, ascending.
    [[nodiscard]] std::map<std::int32_t, int> studs_by_owner(const PlacedBrick& brick, int z) const;

    /// Python's `_link`: records the contacts of a piece with the pieces in the layer above it, then the layer below
    /// it, each in index order, on both sides.
    /// @param index the piece; its own contact list is empty.
    void link(std::size_t index);

    /// Python's `_unlink`: removes every contact of a piece, on both sides.
    /// @param index the piece.
    void unlink(std::size_t index);

    /// Counts a piece as used in the attached stock, if any.
    /// @param brick the piece.
    /// @throws itb::Error for an L piece with a stock attached.
    void take_from_stock(const PlacedBrick& brick);

    /// Counts a piece as no longer used in the attached stock, if any.
    /// @param brick the piece.
    /// @throws itb::Error for an L piece with a stock attached.
    void give_to_stock(const PlacedBrick& brick);

    /// Undoes an add: the last slot goes away.
    /// @param entry the change.
    void undo(const Added& entry);

    /// Undoes a remove: the piece is back in its slot.
    /// @param entry the change.
    void undo(const Removed& entry);

    /// Undoes the cells grow filled.
    /// @param entry the change.
    void undo(const Filled& entry);

    GridShape shape_;                                 ///< The grid's size [z, y, x].
    int base_layers_;                                 ///< The stand's plate layers.
    std::vector<std::int32_t> owner_;                 ///< [z, y, x] piece index per cell, -1 for none (C order).
    std::optional<std::vector<std::uint8_t>> grid_;   ///< [z, y, x] filled cells (C order), if any.
    std::optional<Grid3D<std::uint8_t>> fill_;        ///< [z, y, x] cells pieces may grow into, if any.
    Stock* stock_{nullptr};                           ///< The attached stock, not owned; nullptr for none.
    std::vector<std::optional<PlacedBrick>> bricks_;  ///< Every slot, nothing for a removed piece.
    analysis::Contacts contacts_;                     ///< The contact list of every slot.
    std::optional<std::vector<LogEntry>> log_;        ///< The changes since start_log, or nothing when not logging.
};

}  // namespace itb::packing

#endif  // ITB_PACKING_ASSEMBLY_HPP
