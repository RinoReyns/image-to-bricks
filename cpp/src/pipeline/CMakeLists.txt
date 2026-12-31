itb_add_module(
    pipeline
    SOURCES build_log.cpp build_model.cpp placement.cpp run_build.cpp shape_edit_log.cpp write_outputs.cpp
    DEPENDS itb::instructions itb::base itb::colours itb::packing itb::analysis itb::mesh
)
