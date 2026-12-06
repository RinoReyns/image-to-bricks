#ifndef ITB_CORE_OPTIONS_HPP
#define ITB_CORE_OPTIONS_HPP

/// @file
/// Every setting of a build, in typed groups with their defaults: the C++ side of `image_to_bricks/options.py`, with
/// the same names and the same defaults (the parity test compares every one of them with the Python values). Functions
/// take `const BuildOptions&`, or the one group they need. Coordinates of boxes are in the figure's own grid at its
/// real size, ends exclusive. Colours are palette ids (consts.hpp).

#include <array>
#include <optional>
#include <string>
#include <vector>

#include "itb/core/consts.hpp"

namespace itb {

inline constexpr double DEFAULT_VOXEL_THRESHOLD = 0.4;            ///< share of the N^3 sub-cells that must be filled
inline constexpr double DEFAULT_THIN_VOXEL_THRESHOLD = 0.2;       ///< the same for thin parts
inline constexpr int DEFAULT_MAX_COLOURS = 8;                     ///< colours kept, the most used first
inline constexpr int DEFAULT_COLOUR_GROUPS = 16;                  ///< k-means clusters of surface colours
inline constexpr int DEFAULT_SMOOTH_ITERATIONS = 2;               ///< speckle clean-up passes
inline constexpr int DEFAULT_ABSORB_MIN_REGION = 3;               ///< smaller colour regions are absorbed
inline constexpr double DEFAULT_TRIM_MIN_FRACTION = 0.15;         ///< share of a ring that the trim must cover
inline constexpr double DEFAULT_TRIM_SNAP_MIN_AREA_RATIO = 0.65;  ///< area ratio of a snapped trim part
inline constexpr double DEFAULT_CARVE_FROM_HEIGHT = 0.22;   ///< share of the figure height where the carving starts
inline constexpr double DEFAULT_CARVE_TO_HEIGHT = 0.48;     ///< share of the figure height where it ends
inline constexpr int DEFAULT_PROP_SIZE_STUDS = 2;           ///< edge of a prop post
inline constexpr int DEFAULT_GROUND_MIN_COLUMN_PLATES = 3;  ///< shortest column that is reached down to the ground
inline constexpr int DEFAULT_TIE_MAX_RECOLOURED_CELLS = 4;  ///< visible cells a tie may recolour
inline constexpr int DEFAULT_TIE_MIN_HANGING_PIECES = 5;    ///< pieces a weak joint must hang to be fixed
inline constexpr int DEFAULT_TIE_DROP_MAX_PIECES = 6;       ///< largest floating group that is removed
inline constexpr int DEFAULT_RETILE_REACH_STUDS = 3;        ///< window around a weak joint that may be re-tiled
inline constexpr int DEFAULT_BASE_MARGIN_STUDS = 3;         ///< base around the footprint, when not automatic
/// Degrees the model may tilt about the base edge before it tips (`MIN_TIP_ANGLE` in analysis/stability.py; it moves
/// there when stability is ported).
inline constexpr double DEFAULT_MIN_TIP_ANGLE_DEGREES = 15.0;
inline constexpr int DEFAULT_CORNER_RADIUS_STUDS = 3;     ///< corner radius of the rounded base
inline constexpr int DEFAULT_BASE_COLOUR_ID = 8;          ///< palette id of Dark Bluish Gray
inline constexpr int DEFAULT_FOOTPRINT_LAYERS = 3;        ///< lowest figure layers that make the footprint
inline constexpr int DEFAULT_BASE_TIE_EVERY_STUDS = 4;    ///< studs of seam per tie in a sparse base layer
inline constexpr double DEFAULT_BASE_MIN_BRIDGED = 0.75;  ///< share of the joints a base layer should span

/// A half-open range of cells along one axis (a Python `slice(start, stop)`); `stop` is excluded.
struct CellRange {
    int start = 0;  ///< first cell
    int stop = 0;   ///< first cell after the range
};

/// A box of the figure's grid, one range per axis.
struct Box {
    CellRange z;  ///< plate layers
    CellRange y;  ///< rows
    CellRange x;  ///< columns
};

/// --color-alias: a matched colour is used as another one.
struct ColourAlias {
    int matched_colour_id = 0;  ///< the colour the sampling finds
    int used_colour_id = 0;     ///< the colour that is used instead
};

/// A plate size in studs.
struct PlateSize {
    int long_side = 0;   ///< studs along the long side
    int short_side = 0;  ///< studs along the short side
};

/// Plate sizes that the base may buy: the standard sizes with a price (`BASE_BUY_SIZES` in base/base_packer.py).
inline constexpr auto DEFAULT_BASE_BUY_SIZES = std::to_array<PlateSize>({
    {.long_side = 8, .short_side = 2},
    {.long_side = 4, .short_side = 4},
    {.long_side = 6, .short_side = 1},
    {.long_side = 4, .short_side = 2},
    {.long_side = 3, .short_side = 2},
    {.long_side = 4, .short_side = 1},
    {.long_side = 2, .short_side = 2},
    {.long_side = 3, .short_side = 1},
    {.long_side = 2, .short_side = 1},
    {.long_side = 1, .short_side = 1},
});

/// Largest plate the base may use (`BASE_MAX_PLATE` in base/base_packer.py).
inline constexpr PlateSize DEFAULT_BASE_MAX_PLATE{.long_side = 16, .short_side = 16};

/// --front-oval: concentric colour bands on a box of the front view (`FrontOval` in colours/fur_ovals.py).
struct FrontOval {
    int z0 = 0;                   ///< first plate layer
    int z1 = 0;                   ///< layer after the last one
    int h0 = 0;                   ///< first horizontal cell (x when the figure faces -y or +y, else y)
    int h1 = 0;                   ///< cell after the last one
    std::vector<int> colour_ids;  ///< band colours from the middle outwards
};

/// --accent: a piece of one colour placed inside a box (chrome buckle, eye). Called `Accent` in Python; that name
/// belongs to the placed accent of the model here.
struct AccentOption {
    Box box;                            ///< where the piece goes
    int colour_id = 0;                  ///< colour of the piece
    int width_studs = 0;                ///< piece width
    int depth_studs = 0;                ///< piece depth
    std::string note;                   ///< the label of the special part
    std::optional<int> only_colour_id;  ///< only cells of this colour take it; none = any colour
};

/// --paint / --paint-deep: the cells of a box take a colour.
struct Paint {
    Box box;               ///< the painted cells
    int colour_id = 0;     ///< the colour
    bool is_deep = false;  ///< also the cells behind the surface
};

/// --base-zone: a pond or a path of one colour on the base.
struct BaseZone {
    int colour_id = 0;  ///< the colour
    std::string kind;   ///< "pond" or "path"
    std::string side;   ///< the side it reaches: "left", "right", "up" or "down"
    double size = 0.0;  ///< size, as given on the command line
};

/// One hand-placed base plate of --base-layout (layout coordinates, layer 1 = bottom).
struct LayoutPiece {
    int layer = 0;      ///< plate layer
    int x = 0;          ///< studs from the corner of the base
    int y = 0;          ///< studs from the corner of the base
    int width = 0;      ///< studs along x
    int depth = 0;      ///< studs along y
    int colour = 0;     ///< palette colour id
    std::string shape;  ///< note of a special piece; empty for a plain plate
};

/// The layered base packer (`LayeredBaseOptions` in base/base_packer.py).
struct LayeredBaseOptions {
    int hidden_layers = 0;  ///< bottom layers nobody sees, any colour (no default in Python: the parity data uses 0)
    int sparse_layers = 0;  ///< the lowest of those that are sparse tie layers
    int tie_every = DEFAULT_BASE_TIE_EVERY_STUDS;  ///< studs of seam per tie in a sparse layer
    PlateSize max_plate = DEFAULT_BASE_MAX_PLATE;  ///< largest plate in studs
    std::vector<PlateSize> buy_sizes =
        std::vector<PlateSize>(DEFAULT_BASE_BUY_SIZES.begin(), DEFAULT_BASE_BUY_SIZES.end());  ///< sizes to buy
    double min_bridged = DEFAULT_BASE_MIN_BRIDGED;  ///< share of the joints above that each full layer should span
};

/// How the mesh becomes cells.
struct VoxelOptions {
    int supersample = 1;  ///< odd N > 1: voxelise at N x resolution, keep a cell if enough of it is inside
    double threshold = DEFAULT_VOXEL_THRESHOLD;  ///< share of the N^3 sub-cells that must be filled
    std::optional<double> thin_threshold = DEFAULT_THIN_VOXEL_THRESHOLD;  ///< the same for thin parts; none = no rule
    std::optional<Box> box;               ///< region with its own threshold (a thin blade)
    std::optional<double> box_threshold;  ///< threshold inside box
};

/// How surface colours become palette colours, and the hand-made colour edits.
struct ColourOptions {
    std::optional<std::vector<int>> allowed_colour_ids;    ///< --colors; none = the whole palette
    std::vector<ColourAlias> colour_alias;                 ///< --color-alias, in the order given
    int max_colours = DEFAULT_MAX_COLOURS;                 ///< keep the N most-used colours; 0 = no limit
    int colour_groups = DEFAULT_COLOUR_GROUPS;             ///< k-means clusters of surface colours; 0 = off
    int smooth_iterations = DEFAULT_SMOOTH_ITERATIONS;     ///< speckle clean-up passes
    int absorb_min_region = DEFAULT_ABSORB_MIN_REGION;     ///< smaller regions are absorbed by their neighbours
    std::optional<Rgb> missing_rgb;                        ///< the colouriser's "no data" grey, filled from neighbours
    std::vector<int> trim_colour_ids;                      ///< thin trim colours completed to full rings
    double trim_min_fraction = DEFAULT_TRIM_MIN_FRACTION;  ///< share of a ring the trim must cover to be completed
    int trim_snap_layers = 0;                              ///< ring-less trim snaps to a ring within N layers; 0 = off
    double trim_snap_min_area_ratio = DEFAULT_TRIM_SNAP_MIN_AREA_RATIO;  ///< snapped area within [r, 1/r]; 0 = off
    int despeckle_max_cells = 0;            ///< lone colour patches up to N cells per layer take the neighbours' colour
    bool neutral_enclaves = false;          ///< light grey / white regions enclosed by colour take that colour
    int dark_enclave_max_cells = 0;         ///< small regions inside a Black part become Black; 0 = off
    std::vector<FrontOval> front_ovals;     ///< oval fur bands on the front
    std::vector<Paint> paints;              ///< hand-painted details
    std::vector<AccentOption> accents;      ///< pieces of one colour inside boxes
    bool carve_gap = false;                 ///< separate a layer (cape) from the body by a gap
    int carve_colour_id = BLACK_COLOUR_ID;  ///< colour of the gap's walls
    double carve_from_height = DEFAULT_CARVE_FROM_HEIGHT;  ///< share of the figure height where the carving starts
    double carve_to_height = DEFAULT_CARVE_TO_HEIGHT;      ///< and where it ends
};

/// Edits of the cell grid before packing.
struct ShapeOptions {
    std::optional<std::string> front;               ///< "-y", "+y", "-x" or "+x": the side the figure's face looks to
    int shell_thickness_studs = 1;                  ///< hollow wall thickness (sideways); tops and bottoms stay 1 plate
    bool thicken_thin = false;                      ///< widen 1-stud-wide parts to 2 so they hold together
    std::optional<Box> thicken_box;                 ///< where to thicken; none = everywhere
    std::vector<Box> thicken_sheet_boxes;           ///< 1-plate sheets (hat brim) get a second plate
    int sheet_direction = 1;                        ///< +1 = the second plate goes above the sheet, -1 = below
    std::optional<Box> prop_box;                    ///< a post under the lowest hanging cell inside it
    int prop_size_studs = DEFAULT_PROP_SIZE_STUDS;  ///< edge of the post
    std::optional<int> prop_colour_id;              ///< colour of the post; none = Black
    std::vector<Box> drop_boxes;                    ///< filled cells removed
    int fill_pinholes_max_cells = 0;                ///< see-through holes up to N cells closed; 0 = off
    bool open_gaps = false;               ///< single-cell spurs that close a gap between two parts are removed
    int join_corners_max_cells = 0;       ///< corner-only steps in thin parts get a cell between; 0 = off
    int ground_overhangs_max_plates = 0;  ///< columns starting up to N plates in the air reach down; 0 = off
    int ground_min_column_plates = DEFAULT_GROUND_MIN_COLUMN_PLATES;  ///< ...if the column above is this tall
};

/// How cells become pieces.
struct PackingOptions {
    bool hidden_any_colour = true;  ///< pieces may span hidden cells of any colour
    bool prefer_bricks = false;     ///< bricks first over the whole figure
    bool harmonize_bricks = false;  ///< merge colour differences inside each 3-layer band
    bool merge_plates = false;      ///< neighbouring plates that fill a standard plate exactly are merged
    int anchor_floating = 0;        ///< floating plates re-tiled with a supported neighbour: 0 off, 1 plates, 2 bricks
};

/// Passes after packing that make the model hold together and use fewer small pieces.
struct RepairOptions {
    bool tie_repair = true;                                           ///< re-tile around loose / single-stud joints
    int tie_max_recoloured_cells = DEFAULT_TIE_MAX_RECOLOURED_CELLS;  ///< visible cells a tie may recolour
    int tie_min_hanging_pieces = DEFAULT_TIE_MIN_HANGING_PIECES;      ///< fix joints hanging this many pieces
    int tie_drop_max_pieces = DEFAULT_TIE_DROP_MAX_PIECES;            ///< floating groups this small are removed
    bool retile = true;             ///< after the ties: re-tile around the single-stud joints that are left
    std::optional<Box> retile_box;  ///< only joints rooted inside; none = all
    int retile_reach_studs = DEFAULT_RETILE_REACH_STUDS;  ///< window around a weak joint that may be re-tiled
    int retile_drop_max_pieces = 1;  ///< pieces a re-tiling may leave floating (and remove) per joint
    bool cleanup_small = false;      ///< lossless re-tiling around 1x1 pieces
    int cleanup_extra_stacks = 0;    ///< extra exact stacks the clean-up may create per group
    int cleanup_extra_seams = 0;     ///< extra aligned seams the clean-up may create per group
    bool use_l_pieces = false;       ///< owned L pieces replace small pieces
    std::vector<Box> l_skip_boxes;   ///< pieces touching these are never swapped for an L
};

/// The stand under the figure.
struct BaseOptions {
    int plates = 0;       ///< plates in the stand (0 = no base)
    int brick_bands = 0;  ///< lowest N bands of 3 layers packed as bricks (needs plates >= 3N + 1)
    int margin_studs = DEFAULT_BASE_MARGIN_STUDS;  ///< base around the footprint (when not automatic)
    bool is_margin_auto = true;                    ///< smallest margin that reaches min_tip_angle_degrees
    double min_tip_angle_degrees = DEFAULT_MIN_TIP_ANGLE_DEGREES;  ///< tilt the stand must allow
    std::string shape = "rect";                                    ///< "rect" or "rounded"
    int corner_radius_studs = DEFAULT_CORNER_RADIUS_STUDS;         ///< for the rounded shape
    int colour_id = DEFAULT_BASE_COLOUR_ID;                        ///< colour of the stand
    int footprint_layers = DEFAULT_FOOTPRINT_LAYERS;               ///< footprint = the lowest N figure layers; 0 = all
    std::vector<BaseZone> zones;                                   ///< ponds and paths
    int zone_seed = 1;                                             ///< shapes of the ponds / paths
    bool hidden_any_colour = true;              ///< with a stock: base cells nobody sees may be any colour
    std::optional<LayeredBaseOptions> layered;  ///< the layered base packer; none = the plate / brick packer
    std::vector<LayoutPiece> layout;            ///< hand-built base plates used exactly
    std::string layout_path;                    ///< the layout file, for the console line
    std::vector<int> fill_colour_ids;           ///< short base pieces take a spare owned colour
};

/// What is written besides the instructions.
struct OutputOptions {
    bool write_views = true;       ///< flat front / back / left / right views
    bool debug = false;            ///< raw voxel image + placement check with diagnostic images
    bool make_pdf = false;         ///< instruction PDF (--pdf)
    bool show_layer_below = true;  ///< layer maps also show the layer below, hatched
};

/// All settings of one build.
struct BuildOptions {
    VoxelOptions voxel;      ///< mesh -> cells
    ColourOptions colour;    ///< surface colours -> palette colours
    ShapeOptions shape;      ///< edits of the cell grid
    PackingOptions packing;  ///< cells -> pieces
    RepairOptions repair;    ///< passes after packing
    BaseOptions base;        ///< the stand
    OutputOptions output;    ///< extra files
};

}  // namespace itb

#endif  // ITB_CORE_OPTIONS_HPP
