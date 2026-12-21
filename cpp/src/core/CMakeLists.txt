itb_add_module(
    core
    SOURCES cell_range.cpp consts.cpp csv_reader.cpp model_json.cpp stock.cpp
    DEPENDS itb::json
)
