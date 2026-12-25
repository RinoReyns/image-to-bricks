itb_add_module(
    packing
    SOURCES
        assembly.cpp
        cell_box.cpp
        layer_packer.cpp
        placement.cpp
        retile_setting.cpp
        standard_sizes.cpp
        structural_score.cpp
    DEPENDS itb::analysis itb::core
)
