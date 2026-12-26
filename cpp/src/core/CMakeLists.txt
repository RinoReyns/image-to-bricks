itb_add_module(
    core
    SOURCES
        cell_range.cpp
        consts.cpp
        csv_reader.cpp
        front_stud.cpp
        model_json.cpp
        piece_cells.cpp
        stock.cpp
        stock_ledger.cpp
    DEPENDS itb::json
)
