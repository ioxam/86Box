include_guard(GLOBAL)

# These flags are GCC/Clang style and are not valid for MSVC's `cl` frontend.
if(NOT CMAKE_C_COMPILER_ID MATCHES "GNU|Clang|AppleClang|IntelLLVM")
    message(WARNING "Compiler '${CMAKE_C_COMPILER_ID}' is not supported; skipping GCC/Clang-style default flags")
    return()
endif()

# Common warnings and behavior flags.
add_compile_options(
    -fomit-frame-pointer
    -Wall
    -fno-strict-aliasing
    "$<$<COMPILE_LANGUAGE:C>:-Werror=implicit-int>"
    "$<$<COMPILE_LANGUAGE:C>:-Werror=implicit-function-declaration>"
    "$<$<COMPILE_LANGUAGE:C>:-Werror=int-conversion>"
    "$<$<COMPILE_LANGUAGE:C>:-Werror=strict-prototypes>"
    "$<$<COMPILE_LANGUAGE:C>:-Werror=old-style-definition>"
)

if(ARCH STREQUAL "x86_64")
    add_compile_options(-m64 "$<$<NOT:$<CONFIG:Optimized>>:-march=x86-64>" -msse2 -mfpmath=sse -mstackrealign)
elseif(ARCH STREQUAL "arm64")
    if(APPLE)
        add_compile_options("$<$<NOT:$<CONFIG:Optimized>>:-march=armv8.5-a+simd>")
    else()
        add_compile_options("$<$<NOT:$<CONFIG:Optimized>>:-march=armv8-a>")
    endif()
elseif(ARCH STREQUAL "loongarch64")
    # LSX is a hard requirement for the new dynarec on LoongArch64
    # (codegen_backend_loongarch64_defs.h gates on __loongarch_sx).
    # -march=la464 targets 3A5000-class cores; use la664 for 3A6000-class.
    add_compile_options("$<$<NOT:$<CONFIG:Optimized>>:-march=la464>" -mabi=lp64d -mlsx)
endif()

get_property(_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(CMAKE_BUILD_TYPE STREQUAL "Optimized" OR
   (_multi_config AND "Optimized" IN_LIST CMAKE_CONFIGURATION_TYPES))
    include(NativeCPU)
    foreach(lang C CXX)
        resolve_native_cpu_flags("${lang}" _native_flags)
        list(JOIN _native_flags " " _native_flags)
        # Configuration flags also reach the local LTO link.
        string(APPEND CMAKE_${lang}_FLAGS_OPTIMIZED " ${_native_flags}")
        if(lang STREQUAL "C")
            string(APPEND CMAKE_ASM_FLAGS_OPTIMIZED " ${_native_flags}")
        endif()
        if(_native_flags_COMPILE_ONLY)
            list(JOIN _native_flags_COMPILE_ONLY " " _native_compile_flags)
            add_compile_options("$<$<AND:$<CONFIG:Optimized>,$<COMPILE_LANGUAGE:${lang}>>:SHELL:${_native_compile_flags}>")
        endif()
    endforeach()
endif()

# MinGW GCC can discard thunks supplied by C++ LTO objects also present
# in the static Qt archives. Keep LTO in the C emulator core on this setup.
if(MINGW AND STATIC_BUILD AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    set(_optimized_compile_lto "$<$<AND:$<CONFIG:Optimized>,$<COMPILE_LANGUAGE:C>>:-flto=auto>")
    set(_optimized_link_lto "-flto=12")
else()
    set(_optimized_compile_lto "$<$<CONFIG:Optimized>:-flto=auto>")
    set(_optimized_link_lto "-flto=auto")
endif()

# Configuration-specific flags.
add_compile_options(
    "$<$<CONFIG:Release>:-g0>"
    "$<$<CONFIG:Release>:-O3>"
    "$<$<CONFIG:Debug>:-ggdb>"
    "$<$<CONFIG:Debug>:-Og>"
    "$<$<CONFIG:UltraDebug>:-O0>"
    "$<$<CONFIG:UltraDebug>:-ggdb>"
    "$<$<CONFIG:UltraDebug>:-g3>"
    "$<$<CONFIG:Optimized>:-O3>"
    "$<$<CONFIG:Optimized>:-ffp-contract=fast>"
    "${_optimized_compile_lto}"
)

add_link_options(
    "$<$<CONFIG:Optimized>:${_optimized_link_lto}>"
)

# Profile-guided optimization, in two builds:
#   -D PGO=GENERATE        instrumented; each run writes a raw profile
#                          (LLVM_PROFILE_FILE for Clang, the object dirs for GCC)
#   -D PGO=<file.profdata> (Clang, merged with llvm-profdata) or
#   -D PGO=USE             (GCC, the profiles beside the objects)
set(PGO "" CACHE STRING "Profile-guided optimization: GENERATE, a Clang .profdata file, or USE (GCC)")
if(PGO)
    if(PGO STREQUAL "GENERATE")
        if(CMAKE_C_COMPILER_ID MATCHES "Clang")
            set(_pgo_flags -fprofile-instr-generate)
        else()
            set(_pgo_flags -fprofile-generate)
        endif()
        add_compile_options(${_pgo_flags})
        add_link_options(${_pgo_flags})
    elseif(CMAKE_C_COMPILER_ID MATCHES "Clang")
        if(NOT EXISTS "${PGO}")
            message(FATAL_ERROR "PGO profile not found: ${PGO}")
        endif()
        # A function the training run never reached has no profile; that is
        # expected, not a problem worth a warning per file.
        add_compile_options("-fprofile-instr-use=${PGO}"
                            -Wno-profile-instr-unprofiled
                            -Wno-profile-instr-missing)
        add_link_options("-fprofile-instr-use=${PGO}")
    elseif(PGO STREQUAL "USE")
        add_compile_options(-fprofile-use -fprofile-partial-training -Wno-missing-profile)
        add_link_options(-fprofile-use)
    else()
        message(FATAL_ERROR "PGO must be GENERATE, a Clang .profdata file, or USE (GCC)")
    endif()
    message(STATUS "Profile-guided optimization: ${PGO}")
endif()

add_compile_definitions(CMAKE)
add_compile_definitions("$<$<CONFIG:Debug>:DEBUG>")

if(WIN32)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
    add_compile_definitions(_CRT_NONSTDC_NO_WARNINGS)
    add_compile_definitions(_WINSOCK_DEPRECATED_NO_WARNINGS)
endif()
