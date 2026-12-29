itb_add_module(
    instructions
    SOURCES csv_text.cpp inventory_csv.cpp ownership_csv.cpp stock_report.cpp text_file.cpp
    DEPENDS itb::analysis itb::core
)
