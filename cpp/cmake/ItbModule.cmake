# itb_add_module(name SOURCES ... [DEPENDS ...]): one static library module, target itb_<name> / itb::<name>,
# with the public headers of cpp/include, our warning flags, floating-point rules and static analysis.
include_guard(GLOBAL)

include(ItbCompilerWarnings)
include(ItbFloatingPoint)
include(ItbStaticAnalysis)

function(itb_add_module name)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "" "" "SOURCES;DEPENDS")
    if(NOT ARG_SOURCES)
        message(FATAL_ERROR "itb_add_module(${name}): SOURCES is empty")
    endif()
    if(ARG_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "itb_add_module(${name}): unknown arguments '${ARG_UNPARSED_ARGUMENTS}'")
    endif()

    set(target itb_${name})
    add_library(${target} STATIC ${ARG_SOURCES})
    add_library(itb::${name} ALIAS ${target})
    target_include_directories(${target} PUBLIC "${PROJECT_SOURCE_DIR}/include")
    target_compile_features(${target} PUBLIC cxx_std_20)
    target_link_libraries(${target} PUBLIC ${ARG_DEPENDS})
    itb_set_warnings(${target})
    itb_set_float_rules(${target})
    itb_enable_static_analysis(${target})
endfunction()
