itb_add_module(
    instructions
    SOURCES
        csv_text.cpp
        drawing.cpp
        inventory_csv.cpp
        ownership_csv.cpp
        png_writer.cpp
        rgb_image.cpp
        stock_report.cpp
        text.cpp
        text_file.cpp
    DEPENDS itb::analysis itb::core
)
target_link_libraries(itb_instructions PRIVATE itb::stb_drawing)
