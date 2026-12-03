# itb_enable_sanitizers(target): AddressSanitizer and UndefinedBehaviorSanitizer on one of our own targets, when
# ITB_ENABLE_SANITIZERS is on (preset linux-sanitize). Every finding ends the test program. Third-party code is not
# instrumented.
include_guard(GLOBAL)

option(ITB_ENABLE_SANITIZERS "Build our own targets with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

set(ITB_SANITIZER_FLAGS -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -g)

if(ITB_ENABLE_SANITIZERS AND NOT CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    message(FATAL_ERROR "ITB_ENABLE_SANITIZERS needs GCC or Clang, not '${CMAKE_CXX_COMPILER_ID}'")
endif()

function(itb_enable_sanitizers target)
    if(ITB_ENABLE_SANITIZERS)
        target_compile_options(${target} PRIVATE ${ITB_SANITIZER_FLAGS})
        # PUBLIC: every program that links an instrumented library needs the sanitizer runtime.
        target_link_options(${target} PUBLIC ${ITB_SANITIZER_FLAGS})
    endif()
endfunction()
