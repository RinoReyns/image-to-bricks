itb_add_module(
    packing
    SOURCES
        assembly.cpp
        cell_box.cpp
        joint_retile.cpp
        layer_packer.cpp
        placement.cpp
        retile_setting.cpp
        standard_sizes.cpp
        structural_score.cpp
        tie_candidates.cpp
        tie_growth.cpp
        tie_region.cpp
        tie_repair.cpp
        tilings.cpp
    DEPENDS itb::analysis itb::core itb::numeric
)
