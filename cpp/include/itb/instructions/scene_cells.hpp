#ifndef ITB_INSTRUCTIONS_SCENE_CELLS_HPP
#define ITB_INSTRUCTIONS_SCENE_CELLS_HPP

/// @file
/// The cells, colours and piece numbers that the isometric pictures of the instructions are made of
/// (`instruction_parts.cells_covered_by_pieces`, `cells_coloured_by_pieces`, `piece_numbers_by_cell`), the fade of
/// the earlier layers of a step picture, and the cut of a scene to the part a picture shows. Pieces are named by their
/// index in the caller's `std::vector<PlacedBrick>` (Python: the list it passes).

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "itb/analysis/build_order.hpp"
#include "itb/core/grid.hpp"
#include "itb/core/model.hpp"
#include "itb/instructions/build_maps.hpp"
#include "itb/instructions/iso_render.hpp"
#include "itb/instructions/rgb_image.hpp"

namespace itb::instructions {

/// Python's `EARLIER_STEPS_FADE` (and the 0.55 of `generate_cumulative_layer_renders`): how far the layers below the
/// current one are faded toward white in a step picture.
inline constexpr double EARLIER_LAYERS_FADE = 0.55;

/// The pieces 0 .. count - 1: all pieces of a model, in the order of its list.
/// @param piece_count how many pieces the model has
/// @return their indices
[[nodiscard]] std::vector<std::size_t> all_pieces(std::size_t piece_count);

/// Python's `cells_covered_by_pieces`.
/// @param bricks the model's pieces
/// @param pieces the pieces to mark
/// @param shape the size of the grid; every piece lies inside it
/// @return [z, y, x] 1 on every cell a piece covers (an L piece: not its notch), 0 elsewhere
/// @throws itb::Error when a piece index is out of range or a piece lies outside the grid
[[nodiscard]] Grid3D<std::uint8_t> cells_covered_by_pieces(std::span<const PlacedBrick> bricks,
                                                           std::span<const std::size_t> pieces, const GridShape& shape);

/// Python's `cells_coloured_by_pieces`; a later piece paints over an earlier one.
/// @param bricks the model's pieces
/// @param pieces the pieces to paint
/// @param shape the size of the grid; every piece lies inside it
/// @return the colour of every cell in the order of the grid; black where no piece is
/// @throws itb::Error when a piece index is out of range or a piece lies outside the grid
[[nodiscard]] std::vector<Rgb> cells_coloured_by_pieces(std::span<const PlacedBrick> bricks,
                                                        std::span<const std::size_t> pieces, const GridShape& shape);

/// Python's `piece_numbers_by_cell`; a later piece writes over an earlier one.
/// @param bricks the model's pieces
/// @param pieces the pieces to number
/// @param shape the size of the grid; every piece lies inside it
/// @return [z, y, x] the 1-based position in `pieces` of the piece on each cell, 0 where no piece is
/// @throws itb::Error when a piece index is out of range or a piece lies outside the grid
[[nodiscard]] Grid3D<std::int32_t> piece_numbers_by_cell(std::span<const PlacedBrick> bricks,
                                                         std::span<const std::size_t> pieces, const GridShape& shape);

/// The fade of a step picture: Python's `(colour.astype(np.float32) * (1 - fade) + 255 * fade).astype(np.uint8)`, in
/// single precision as numpy computes it.
/// @param colour the colour
/// @param fade 0 = the colour, 1 = white
/// @return the faded colour
[[nodiscard]] Rgb faded_in_single_precision(Rgb colour, double fade);

/// The colours of a step picture: Python fades the colours of every layer below the step and keeps the step's own
/// (the layers above it are cut off).
/// @param colours the colours of the cells, in the order of the grid
/// @param shape the size of the grid
/// @param layer the step's layer (model z)
/// @return every colour faded by `EARLIER_LAYERS_FADE`, except the ones of the step's layer
[[nodiscard]] std::vector<Rgb> faded_except_layer(std::span<const Rgb> colours, const GridShape& shape, int layer);

/// The cells of a step picture without the sub-assemblies of a build that are placed after the step (Python's
/// `cells &= ~cells_covered_by_pieces(sub-assembly)` for every direct sub-assembly with `join_layer > layer`).
/// @param cells the cells of the build
/// @param build the build: its direct sub-assemblies
/// @param bricks the model's pieces
/// @param layer the step's layer (model z)
/// @return the cells built through the step
[[nodiscard]] Grid3D<std::uint8_t> cells_without_later_subassemblies(const Grid3D<std::uint8_t>& cells,
                                                                     const analysis::Build& build,
                                                                     std::span<const PlacedBrick> bricks, int layer);

/// The layers and the region a picture shows of a scene: Python's `[first_layer:end_layer, y0:y1, x0:x1]`.
struct SceneCut {
    int first_layer = 0;  ///< the lowest layer shown
    int end_layer = 0;    ///< the layer after the highest one shown
    GridRegion region;    ///< the rows and columns shown
};

/// The shape of a cut.
/// @param cut the cut; its ends are not before its starts
/// @return the number of layers, rows and columns it holds
[[nodiscard]] GridShape cut_shape(const SceneCut& cut);

/// Python's `grid[first_layer:end_layer, y0:y1, x0:x1]` of a grid.
/// @param grid the grid
/// @param cut the cells to keep; inside the grid
/// @return the kept cells
/// @throws itb::Error when the cut is not inside the grid
[[nodiscard]] Grid3D<std::uint8_t> cut_cells(const Grid3D<std::uint8_t>& grid, const SceneCut& cut);

/// The same cut of a scene: its cells, colours and piece numbers.
/// @param scene the scene
/// @param cut the cells to keep; inside the scene
/// @return the kept part
/// @throws itb::Error when the cut is not inside the scene
[[nodiscard]] VoxelScene cut_scene(const VoxelScene& scene, const SceneCut& cut);

}  // namespace itb::instructions

#endif  // ITB_INSTRUCTIONS_SCENE_CELLS_HPP
