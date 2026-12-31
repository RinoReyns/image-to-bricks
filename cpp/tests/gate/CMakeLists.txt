# Gate P7 (PLAN.md): the program that writes the outputs of a golden build made in C++, for the side-by-side review
# of cpp/tools/parity/side_by_side.py. It runs only on the build machine, so cross builds leave it out; it lands in
# <build>/tools, away from the test programs that cpp/tools/run_android_tests.py runs.
if(NOT CMAKE_CROSSCOMPILING)
    add_executable(itb_golden_outputs golden_outputs.cpp)
    set_target_properties(itb_golden_outputs PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/tools")
    set(ITB_GOLDEN_OUTPUTS_DEPENDS itb_golden_builds itb::pipeline itb::instructions)
    itb_check_link_order(itb_golden_outputs ${ITB_GOLDEN_OUTPUTS_DEPENDS})
    target_link_libraries(itb_golden_outputs PRIVATE ${ITB_GOLDEN_OUTPUTS_DEPENDS})
    itb_add_test_data_folders(itb_golden_outputs)
    itb_apply_target_rules(itb_golden_outputs)

    add_test(
        NAME itb_golden_outputs.WritesTheInstructionsOfTheBear
        COMMAND itb_golden_outputs bear "${CMAKE_CURRENT_BINARY_DIR}/bear_outputs"
    )
    set_tests_properties(
        itb_golden_outputs.WritesTheInstructionsOfTheBear
        PROPERTIES PASS_REGULAR_EXPRESSION "bear_instructions\\.pdf"
    )
endif()
