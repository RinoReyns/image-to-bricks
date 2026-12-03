# itb_set_float_rules(target): the same floating-point results on every platform (PLAN.md 4.4).
# No fast-math, and no fused multiply-add: Clang on arm64 contracts by default, which changes results.
include_guard(GLOBAL)

function(itb_set_float_rules target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /fp:precise)
    else()
        target_compile_options(${target} PRIVATE -ffp-contract=off)
    endif()
endfunction()
