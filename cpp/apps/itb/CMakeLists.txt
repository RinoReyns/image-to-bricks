# The command-line program. Its code is a module of its own, so that the tests run it on every platform.
itb_add_module(cli SOURCES command_line.cpp DEPENDS itb::mesh)

add_executable(itb main.cpp)
target_link_libraries(itb PRIVATE itb::cli)
itb_apply_target_rules(itb)
