# itb_add_module(name SOURCES ... [DEPENDS ...]): one static library module, target itb_<name> / itb::<name>,
# with the public headers of cpp/include and our target rules.
include_guard(GLOBAL)

include(ItbCompilerWarnings)
include(ItbCoverage)
include(ItbFloatingPoint)
include(ItbSanitizers)
include(ItbStaticAnalysis)

# itb_apply_target_rules(target): everything each of our own targets gets (warnings as errors, floating-point rules,
# and the checks the preset switches on).
function(itb_apply_target_rules target)
    itb_set_warnings(${target})
    itb_set_float_rules(${target})
    itb_enable_static_analysis(${target})
    itb_enable_sanitizers(${target})
    itb_enable_coverage(${target})
endfunction()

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
    itb_apply_target_rules(${target})
endfunction()
