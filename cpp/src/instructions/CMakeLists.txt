itb_add_module(
    instructions
    SOURCES
        build_maps.cpp
        csv_text.cpp
        drawing.cpp
        elevation.cpp
        inventory_csv.cpp
        iso_render.cpp
        layer_below.cpp
        layer_map.cpp
        layer_names.cpp
        map_legend.cpp
        ownership_csv.cpp
        piece_colours.cpp
        png_writer.cpp
        rgb_image.cpp
        scene_cells.cpp
        step_pictures.cpp
        stock_report.cpp
        subassembly_pictures.cpp
        text.cpp
        text_file.cpp
        view_sides.cpp
    DEPENDS itb::analysis itb::core
)
target_link_libraries(itb_instructions PRIVATE itb::stb_drawing)
