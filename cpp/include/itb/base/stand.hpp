#ifndef ITB_BASE_STAND_HPP
#define ITB_BASE_STAND_HPP

/// @file
/// The stand under the figure as cells (`image_to_bricks/base/stand.py`): the outline, the visible cells, the ponds and
/// paths of the zones, and `add_base`, which pads the figure's arrays and puts the stand under it. Arrays are [z, y, x]
/// (one layer: [1, y, x]); x and y are in studs, z in plate layers; the stand is the lowest `base.plates` layers.
/// `choose_base_margin` finds the automatic margin with the stability check.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "itb/core/grid.hpp"
#include "itb/core/options.hpp"

namespace itb::base {

/// The smallest margin the automatic margin tries, in studs (Python's `BASE_MARGIN_MIN`).
inline constexpr int BASE_MARGIN_MIN = 2;
/// The largest margin the automatic margin tries, in studs (Python's `BASE_MARGIN_MAX`).
inline constexpr int BASE_MARGIN_MAX = 12;

/// How many studs one colour of the zones covers (a part of the console line "Base zones").
struct ZoneStuds {
    int colour_id{0};       ///< the colour
    std::int64_t studs{0};  ///< studs of the outline that have it

    /// Compares two entries.
    /// @param left first entry.
    /// @param right second entry.
    /// @return true when colour and studs are equal.
    friend bool operator==(const ZoneStuds& left, const ZoneStuds& right) = default;
};

/// The zones of a stand, as the console line "Base zones (seed N): ..." reports them.
struct ZoneSummary {
    std::vector<ZoneStuds> zones;       ///< the painted colours, in colour id order
    std::int64_t base_colour_studs{0};  ///< studs of the outline no zone covers

    /// Compares two summaries.
    /// @param left first summary.
    /// @param right second summary.
    /// @return true when all fields are equal.
    friend bool operator==(const ZoneSummary& left, const ZoneSummary& right) = default;
};

/// The numbers of the console line "Base: ..." of `add_base`.
struct StandSummary {
    int outline_width{0};              ///< studs of the outline's bounding box along x
    int outline_depth{0};              ///< studs along y
    std::int64_t outline_studs{0};     ///< studs in the outline
    std::int64_t footprint_studs{0};   ///< studs of the figure's footprint
    std::optional<ZoneSummary> zones;  ///< the zones' studs; nothing without zones
};

/// What `add_base` returns.
struct StandGrids {
    Grid3D<std::uint8_t> grid;     ///< [z, y, x] filled cells: the figure shifted up, the stand under it
    Grid3D<std::uint8_t> colours;  ///< [z, y, x] palette ids
    Grid3D<std::uint8_t> visible;  ///< [z, y, x] cells seen from outside
    Grid3D<std::uint8_t> outline;  ///< [1, y, x] the stand's outline
    StandSummary summary;          ///< what Python prints
};

/// Python's `base_visibility`: the base cells seen from outside, the rim (side face) of every base layer plus the top
/// layer's cells with no figure directly above them.
/// @param grid [z, y, x] the cells with the stand's layers at the bottom.
/// @param base_layers the stand's plate layers, at least 1 and at most the layers of the grid.
/// @return [base_layers, y, x] the visible base cells.
/// @throws itb::Error when base_layers is outside 1 .. layers of the grid.
[[nodiscard]] Grid3D<std::uint8_t> base_visibility(const Grid3D<std::uint8_t>& grid, std::size_t base_layers);

/// Python's `base_zone_map`: the colour id of every stud of the outline (0 = none); the zones are painted in order, so
/// a later one covers an earlier one.
/// @param outline [1, y, x] the stand's outline.
/// @param free [1, y, x] the studs with no figure above, where a zone is seen.
/// @param zones the ponds and paths.
/// @param seed the seed of the wave phases; numpy accepts 0 .. 2^32 - 1.
/// @return [1, y, x] the colour ids.
/// @throws itb::Error for an empty outline, a negative seed or a zone that is not a pond or a path of a known side.
[[nodiscard]] Grid3D<std::uint8_t> base_zone_map(const Grid3D<std::uint8_t>& outline, const Grid3D<std::uint8_t>& free,
                                                 const std::vector<BaseZone>& zones, int seed);

/// Python's `add_base`: pads the three arrays by the margin on every side and `base.plates` empty layers below, puts
/// the stand under the figure (its outline from the footprint of the lowest `footprint_layers` figure layers), paints
/// the zones and finds the visible cells of the stand.
/// @param grid [z, y, x] the figure's filled cells.
/// @param voxel_colours [z, y, x] the figure's colours.
/// @param visible [z, y, x] the figure's cells seen from outside.
/// @param base the stand's settings; the margin is the one to use (not the automatic one).
/// @return the padded arrays, the outline and the numbers of the console line.
/// @throws itb::Error when the arrays differ in shape, `base.plates` is below 1, the figure's footprint is empty or the
/// zones are not valid (see base_zone_map).
[[nodiscard]] StandGrids add_base(const Grid3D<std::uint8_t>& grid, const Grid3D<std::uint8_t>& voxel_colours,
                                  const Grid3D<std::uint8_t>& visible, const BaseOptions& base);

/// What `choose_base_margin` chose (Python prints it; the warning when `is_stable` is false).
struct AutomaticMargin {
    int margin_studs{0};    ///< the margin chosen
    bool is_stable{false};  ///< whether that margin reaches the minimum tip angle

    /// Compares two choices.
    /// @param left first choice.
    /// @param right second choice.
    /// @return true when margin and flag are equal.
    friend bool operator==(const AutomaticMargin& left, const AutomaticMargin& right) = default;
};

/// Python's `choose_base_margin`: the smallest margin in BASE_MARGIN_MIN .. BASE_MARGIN_MAX whose stand (add_base with
/// that margin, empty colours and visible cells) keeps the centre of mass of the hollow figure and stand at least
/// `base.min_tip_angle_degrees` from tipping (`stability_check`); BASE_MARGIN_MAX when none does.
/// @param grid [z, y, x] the figure's filled cells.
/// @param base the stand's settings; its margin is not used.
/// @return the margin and whether it is stable.
/// @throws itb::Error as add_base.
[[nodiscard]] AutomaticMargin choose_base_margin(const Grid3D<std::uint8_t>& grid, const BaseOptions& base);

}  // namespace itb::base

#endif  // ITB_BASE_STAND_HPP
