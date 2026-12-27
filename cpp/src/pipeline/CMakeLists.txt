itb_add_module(
    pipeline
    SOURCES build_model.cpp placement.cpp
    DEPENDS itb::base itb::colours itb::core itb::mesh itb::packing
)
