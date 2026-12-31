# The command-line program. Its code is a module of its own, so that the tests run it on every platform.
itb_add_module(
    cli
    SOURCES
        build_settings.cpp
        command_line.cpp
        option_parser.cpp
        option_specs.cpp
        parsed_arguments.cpp
        python_text.cpp
        spec_parsing.cpp
    DEPENDS
        itb::pipeline
        itb::instructions
        itb::base
        itb::colours
        itb::packing
        itb::analysis
        itb::mesh
        itb::core
        itb::cli11
)
target_compile_definitions(itb_cli PRIVATE "ITB_FONT_DIR=\"${ITB_FONT_DIR}\"")

add_executable(itb main.cpp)
target_link_libraries(itb PRIVATE itb::cli)
itb_apply_target_rules(itb)
