itb_add_module(
    base
    SOURCES
        base_fill.cpp
        base_fill_model.cpp
        base_layout.cpp
        base_packer.cpp
        base_pieces.cpp
        base_stand.cpp
        base_tie_layer.cpp
        base_ties.cpp
        layout_file.cpp
        stand.cpp
        stand_log.cpp
        stand_zones.cpp
    DEPENDS itb::packing itb::analysis itb::numeric itb::core
)
