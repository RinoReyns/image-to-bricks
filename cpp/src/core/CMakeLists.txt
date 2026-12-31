itb_add_module(
    core
    SOURCES
        cell_range.cpp
        consts.cpp
        csv_reader.cpp
        file_text.cpp
        front_stud.cpp
        model_json.cpp
        number_text.cpp
        piece_cells.cpp
        python_repr.cpp
        scale_boxes.cpp
        stock.cpp
        stock_ledger.cpp
    DEPENDS itb::json
)
