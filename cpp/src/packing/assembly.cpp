#include "itb/packing/assembly.hpp"

#include <cstddef>
#include <cstdint>
#include <format>
#include <map>
#include <optional>
#include <ranges>
#include <utility>
#include <variant>
#include <vector>

#include "cell_box.hpp"
#include "itb/analysis/contact_graph.hpp"
#include "itb/core/error.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/core/stock.hpp"
#include "itb/core/stock_ledger.hpp"

namespace itb::packing {
namespace {

/// The owner of a cell no piece fills.
constexpr std::int32_t NO_OWNER = -1;

/// The box of a piece (Python's `_cells`; an L piece is its whole 2x2 box).
/// @param brick the piece, with non-negative position and positive size.
/// @return the box.
CellBox box_of(const PlacedBrick& brick) {
    const auto z = static_cast<std::size_t>(brick.z);
    const auto y = static_cast<std::size_t>(brick.y);
    const auto x = static_cast<std::size_t>(brick.x);
    return {
        .z_begin = z,
        .z_end = z + static_cast<std::size_t>(brick.h_plates),
        .y_begin = y,
        .y_end = y + static_cast<std::size_t>(brick.d),
        .x_begin = x,
        .x_end = x + static_cast<std::size_t>(brick.w),
    };
}

/// Whether a piece lies inside a grid.
/// @param brick the piece.
/// @param shape the grid's size.
/// @return true when its whole box is inside.
bool is_inside(const PlacedBrick& brick, const GridShape& shape) {
    if (brick.x < 0 || brick.y < 0 || brick.z < 0 || brick.w < 1 || brick.d < 1 || brick.h_plates < 1) {
        return false;
    }
    const CellBox box = box_of(brick);
    return box.z_end <= shape.layers && box.y_end <= shape.rows && box.x_end <= shape.columns;
}

/// The values of an optional grid of a shape.
/// @param grid the grid, or nothing.
/// @param shape the shape it must have.
/// @param name how an error names it.
/// @throws itb::Error when the grid has another shape.
void check_shape(const std::optional<Grid3D<std::uint8_t>>& grid, const GridShape& shape, const char* name) {
    if (grid.has_value() && grid->shape() != shape) {
        throw Error(std::format("the {} of an assembly must have the assembly's shape", name));
    }
}

}  // namespace

Assembly::Assembly(const GridShape& shape, const std::vector<PlacedBrick>& bricks, AssemblyCells cells, int base_layers)
    : shape_(shape),
      base_layers_(base_layers),
      owner_(shape.layers * shape.rows * shape.columns, NO_OWNER),
      fill_(std::move(cells.fill)) {
    check_shape(cells.grid, shape, "grid");
    check_shape(fill_, shape, "fill");
    if (cells.grid.has_value()) {
        grid_.emplace(cells.grid->values().begin(), cells.grid->values().end());
    }
    for (const PlacedBrick& brick : bricks) {
        add(brick);
    }
}

void Assembly::attach_stock(Stock& stock) noexcept {
    stock_ = &stock;
}

Stock* Assembly::stock() const noexcept {
    return stock_;
}

const GridShape& Assembly::shape() const noexcept {
    return shape_;
}

int Assembly::base_layers() const noexcept {
    return base_layers_;
}

const std::vector<std::optional<PlacedBrick>>& Assembly::bricks() const noexcept {
    return bricks_;
}

const PlacedBrick& Assembly::piece(std::size_t index) const {
    if (index >= bricks_.size()) {
        throw Error(std::format("piece {} does not exist", index));
    }
    const std::optional<PlacedBrick>& slot = bricks_.at(index);
    if (!slot.has_value()) {
        throw Error(std::format("piece {} was removed", index));
    }
    return *slot;
}

const analysis::Contacts& Assembly::contacts() const noexcept {
    return contacts_;
}

std::int32_t Assembly::owner_at(const GridIndex& cell) const {
    if (cell.z >= shape_.layers || cell.y >= shape_.rows || cell.x >= shape_.columns) {
        throw Error(std::format("cell [{}, {}, {}] is outside the assembly", cell.z, cell.y, cell.x));
    }
    return owner_.at(ravel_index(cell, shape_));
}

std::optional<Grid3D<std::uint8_t>> Assembly::grid() const {
    if (!grid_.has_value()) {
        return std::nullopt;
    }
    return Grid3D<std::uint8_t>(shape_, *grid_);
}

bool Assembly::is_filled(const GridIndex& cell) const {
    if (!grid_.has_value()) {
        throw Error("the assembly has no grid");
    }
    if (cell.z >= shape_.layers || cell.y >= shape_.rows || cell.x >= shape_.columns) {
        throw Error(std::format("cell [{}, {}, {}] is outside the assembly", cell.z, cell.y, cell.x));
    }
    return grid_->at(ravel_index(cell, shape_)) != 0;
}

const std::optional<Grid3D<std::uint8_t>>& Assembly::fill() const noexcept {
    return fill_;
}

std::size_t Assembly::add(const PlacedBrick& brick) {
    check_inside(brick);
    const std::size_t index = bricks_.size();
    bricks_.emplace_back(brick);
    contacts_.emplace_back();
    set_owner(brick, static_cast<std::int32_t>(index));
    link(index);
    take_from_stock(brick);
    if (log_.has_value()) {
        log_->emplace_back(Added{.index = index});
    }
    return index;
}

void Assembly::remove(std::size_t index) {
    const PlacedBrick brick = piece(index);
    unlink(index);
    set_owner(brick, NO_OWNER);
    bricks_.at(index).reset();
    give_to_stock(brick);
    if (log_.has_value()) {
        log_->emplace_back(Removed{.index = index, .brick = brick});
    }
}

std::size_t Assembly::grow(std::size_t index, const GrowRect& rect) {
    if (!grid_.has_value()) {
        throw Error("grow needs the grid");
    }
    const PlacedBrick old_piece = piece(index);
    const PlacedBrick grown{
        .x = rect.x,
        .y = rect.y,
        .z = old_piece.z,
        .w = rect.width,
        .d = rect.depth,
        .h_plates = old_piece.h_plates,
        .colour = old_piece.colour,
    };
    check_inside(grown);
    std::vector<std::size_t> newly_filled;
    for (const std::size_t place : places_of(box_of(grown), shape_)) {
        if (grid_->at(place) == 0) {
            newly_filled.push_back(place);
        }
        grid_->at(place) = 1;
    }
    remove(index);
    if (log_.has_value()) {
        log_->emplace_back(Filled{.cells = std::move(newly_filled)});
    }
    return add(grown);
}

void Assembly::start_log() {
    log_.emplace();
}

void Assembly::stop_log() noexcept {
    log_.reset();
}

bool Assembly::is_logging() const noexcept {
    return log_.has_value();
}

void Assembly::rollback() {
    if (!log_.has_value()) {
        throw Error("rollback needs a checkpoint (start_log)");
    }
    std::vector<LogEntry> entries = std::move(*log_);
    log_.reset();
    for (const LogEntry& entry : std::views::reverse(entries)) {
        std::visit([this](const auto& change) { undo(change); }, entry);
    }
}

AssemblyAnalysis Assembly::analyse() const {
    analysis::GraphAnalysis graph = analysis::analyse_graph(contacts_);
    AssemblyAnalysis result{
        .component = std::move(graph.component),
        .live_components = {},
        .main_component = 0,
        .bridges = std::move(graph.bridges),
    };
    std::optional<std::size_t> largest;
    for (const analysis::ComponentSize& size : graph.component_sizes) {
        if (!bricks_.at(size.component).has_value()) {
            continue;
        }
        result.live_components.push_back(size);
        if (!largest.has_value() || size.pieces > *largest) {
            largest = size.pieces;
            result.main_component = size.component;
        }
    }
    if (!largest.has_value()) {
        throw Error("an assembly without live pieces has no main part");
    }
    return result;
}

std::vector<LooseGroup> Assembly::loose_groups(const AssemblyAnalysis& analysis) const {
    std::vector<LooseGroup> groups;
    std::map<std::size_t, std::size_t> group_by_component;
    for (std::size_t index = 0; index < bricks_.size(); ++index) {
        const std::size_t component = analysis.component.at(index);
        if (!bricks_.at(index).has_value() || component == analysis.main_component) {
            continue;
        }
        const auto [found, is_new] = group_by_component.try_emplace(component, groups.size());
        if (is_new) {
            groups.push_back({.component = component, .pieces = {}});
        }
        groups.at(found->second).pieces.push_back(index);
    }
    return groups;
}

void Assembly::check_inside(const PlacedBrick& brick) const {
    if (!is_inside(brick, shape_)) {
        throw Error(std::format("a {} x {} x {} piece at ({}, {}, {}) lies outside a grid of {} x {} x {} cells",
                                brick.w, brick.d, brick.h_plates, brick.x, brick.y, brick.z, shape_.columns,
                                shape_.rows, shape_.layers));
    }
}

void Assembly::set_owner(const PlacedBrick& brick, std::int32_t owner) {
    for (const std::size_t place : places_of(box_of(brick), shape_)) {
        owner_.at(place) = owner;
    }
}

std::map<std::int32_t, int> Assembly::studs_by_owner(const PlacedBrick& brick, int z) const {
    std::map<std::int32_t, int> studs;
    if (z < 0 || std::cmp_greater_equal(z, shape_.layers)) {
        return studs;
    }
    const PlacedBrick layer_box{.x = brick.x, .y = brick.y, .z = z, .w = brick.w, .d = brick.d, .h_plates = 1};
    for (const std::size_t place : places_of(box_of(layer_box), shape_)) {
        if (owner_.at(place) != NO_OWNER) {
            ++studs[owner_.at(place)];
        }
    }
    return studs;
}

void Assembly::link(std::size_t index) {
    const PlacedBrick brick = piece(index);
    for (const int z : {brick.z + brick.h_plates, brick.z - 1}) {
        for (const auto& [owner, studs] : studs_by_owner(brick, z)) {
            const auto other = static_cast<std::size_t>(owner);
            contacts_.at(index).set(other, studs);
            contacts_.at(other).set(index, studs);
        }
    }
}

void Assembly::unlink(std::size_t index) {
    for (const analysis::Contact& contact : contacts_.at(index).contacts()) {
        contacts_.at(contact.piece).erase(index);
    }
    contacts_.at(index).clear();
}

void Assembly::take_from_stock(const PlacedBrick& brick) {
    if (stock_ == nullptr) {
        return;
    }
    if (brick.notch != NO_NOTCH) {
        throw Error("an assembly with a stock cannot count L pieces yet (the L-piece ledger comes with P5.5)");
    }
    take_piece(*stock_, make_key(brick.h_plates, brick.w, brick.d, brick.colour));
}

void Assembly::give_to_stock(const PlacedBrick& brick) {
    if (stock_ == nullptr) {
        return;
    }
    if (brick.notch != NO_NOTCH) {
        throw Error("an assembly with a stock cannot count L pieces yet (the L-piece ledger comes with P5.5)");
    }
    give_piece(*stock_, make_key(brick.h_plates, brick.w, brick.d, brick.colour));
}

void Assembly::undo(const Added& entry) {
    if (entry.index + 1 != bricks_.size()) {
        throw Error(std::format("the log undoes the add of piece {}, which is not the last slot", entry.index));
    }
    unlink(entry.index);
    const PlacedBrick added = piece(entry.index);
    set_owner(added, NO_OWNER);
    give_to_stock(added);
    bricks_.pop_back();
    contacts_.pop_back();
}

void Assembly::undo(const Removed& entry) {
    bricks_.at(entry.index) = entry.brick;
    set_owner(entry.brick, static_cast<std::int32_t>(entry.index));
    take_from_stock(entry.brick);
    link(entry.index);
}

void Assembly::undo(const Filled& entry) {
    if (!grid_.has_value()) {
        return;
    }
    for (const std::size_t place : entry.cells) {
        grid_->at(place) = 0;
    }
}

}  // namespace itb::packing
