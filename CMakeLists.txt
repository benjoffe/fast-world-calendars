cmake_minimum_required(VERSION 3.14)
project(fast-world-calendars VERSION 1.0 LANGUAGES C CXX)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 20)

if(NOT MSVC)
  add_compile_options(-Wall -Wextra -O3)
  if(NOT CMAKE_CROSSCOMPILING)
    add_compile_options(-march=native)
  endif()
endif()

option(SANITIZE "Enable -fsanitize=signed-integer-overflow" OFF)
if(SANITIZE)
  add_compile_options(-fsanitize=signed-integer-overflow)
  add_link_options(-fsanitize=signed-integer-overflow)
endif()

include_directories(${CMAKE_SOURCE_DIR})

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/bin)

#---------------------------------------------------------------------------
# Google Benchmark
#---------------------------------------------------------------------------

include(FetchContent)

FetchContent_Declare(
  benchmark
  GIT_REPOSITORY https://github.com/google/benchmark.git
  GIT_TAG        v1.9.1
  SOURCE_DIR     ${CMAKE_SOURCE_DIR}/tp/benchmark
)
set(BENCHMARK_ENABLE_TESTING OFF)
set(BENCHMARK_ENABLE_WERROR OFF CACHE BOOL "" FORCE)
# Pi Zero and other constrained targets can't run CMake probe executables during
# configure; pre-set the regex backend so benchmark skips its try_run checks.
if(NOT HAVE_POSIX_REGEX AND NOT HAVE_STD_REGEX AND NOT HAVE_GNU_POSIX_REGEX)
  set(HAVE_POSIX_REGEX 1 CACHE INTERNAL "")
endif()
FetchContent_MakeAvailable(benchmark)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU")
  # GCC doesn't treat _Static_assert as a keyword in C++ mode, but macOS SDK
  # headers (mach/message.h) use it. Map it to the C++ equivalent.
  target_compile_options(benchmark PRIVATE -D_Static_assert=static_assert)
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  # Homebrew clang 21 flags __COUNTER__ as a C2y extension; benchmark builds
  # with -pedantic-errors which turns that into a hard error.
  target_compile_options(benchmark PRIVATE -Wno-c2y-extensions)
  target_compile_options(benchmark_main PRIVATE -Wno-c2y-extensions)
endif()

#---------------------------------------------------------------------------
# Weekday
#---------------------------------------------------------------------------

add_executable(weekday_test weekday/weekday_test.cpp)
add_executable(weekday_bench weekday/weekday_bench.cpp)
target_link_libraries(weekday_bench benchmark::benchmark)
if(APPLE)
  target_link_options(weekday_bench PRIVATE -Wl,-no_deduplicate)
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(weekday_bench PRIVATE -mno-outline)
  endif()
endif()

#---------------------------------------------------------------------------
# Easter
#---------------------------------------------------------------------------

add_executable(easter_test easter/easter_test.cpp)
add_executable(easter_bench easter/easter_bench.cpp)
target_link_libraries(easter_bench benchmark::benchmark)
if(APPLE)
  target_link_options(easter_bench PRIVATE -Wl,-no_deduplicate)
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(easter_bench PRIVATE -mno-outline)
  endif()
endif()

#---------------------------------------------------------------------------
# Time of Day
#---------------------------------------------------------------------------

add_executable(time_test time/time_test.cpp)
add_executable(time_bench time/time_bench.cpp)
target_link_libraries(time_bench benchmark::benchmark)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  # time_bench.cpp asks the vectorizer to at least try on every -vector loop
  # (some algorithms genuinely can't vectorize, e.g. real 64-bit division) --
  # that's expected and not worth a warning on every build.
  target_compile_options(time_bench PRIVATE -Wno-pass-failed)
endif()
if(APPLE)
  target_link_options(time_bench PRIVATE -Wl,-no_deduplicate)
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(time_bench PRIVATE -mno-outline)
  endif()
endif()

#---------------------------------------------------------------------------
# Hebrew tests
#---------------------------------------------------------------------------

add_executable(hebrew_test hebrew/hebrew_test.cpp)

add_executable(hebrew_test_addmonths hebrew/hebrew_test_addmonths.cpp)

#---------------------------------------------------------------------------
# Optional ICU4X benchmark integration (requires Rust / Cargo)
#---------------------------------------------------------------------------

find_program(CARGO_EXECUTABLE cargo)
if(CARGO_EXECUTABLE)
    set(_ICU4X_DEFAULT ON)
else()
    set(_ICU4X_DEFAULT OFF)
endif()
option(ENABLE_ICU4X "Build and benchmark ICU4X (requires Rust/Cargo)" ${_ICU4X_DEFAULT})
set(ICU4X_PATH "" CACHE PATH "Optional path to a local ICU4X checkout to patch crates.io dependencies")

if(ENABLE_ICU4X)
    if(NOT CARGO_EXECUTABLE)
        message(FATAL_ERROR "ENABLE_ICU4X is ON, but 'cargo' was not found in PATH.")
    endif()

    set(ICU4X_PATCH_ARGS "")
    if(ICU4X_PATH)
        get_filename_component(_ICU4X_ABS_PATH "${ICU4X_PATH}" ABSOLUTE)
        list(APPEND ICU4X_PATCH_ARGS
            --config "patch.crates-io.calendrical_calculations.path=\"${_ICU4X_ABS_PATH}/utils/calendrical_calculations\""
            --config "patch.crates-io.icu_capi.path=\"${_ICU4X_ABS_PATH}/ffi/capi\""
        )
        set(ICU4X_CPP_INCLUDE_DIR "${_ICU4X_ABS_PATH}/ffi/capi/bindings/cpp")
    else()
        execute_process(
            COMMAND ${CARGO_EXECUTABLE} metadata
                --manifest-path "${CMAKE_SOURCE_DIR}/hebrew/icu4x/Cargo.toml"
                --format-version 1
            OUTPUT_VARIABLE _ICU4X_METADATA
            RESULT_VARIABLE _ICU4X_META_RC
            OUTPUT_STRIP_TRAILING_WHITESPACE
        )
        if(NOT _ICU4X_META_RC EQUAL 0)
            message(FATAL_ERROR "cargo metadata failed for hebrew/icu4x/Cargo.toml")
        endif()

        set(_ICU4X_CAPI_MANIFEST "")
        if(CMAKE_VERSION VERSION_GREATER_EQUAL "3.19")
            string(JSON _PKG_COUNT LENGTH "${_ICU4X_METADATA}" packages)
            math(EXPR _PKG_LAST "${_PKG_COUNT} - 1")
            foreach(_IDX RANGE 0 ${_PKG_LAST})
                string(JSON _PKG_NAME GET "${_ICU4X_METADATA}" packages ${_IDX} name)
                if(_PKG_NAME STREQUAL "icu_capi")
                    string(JSON _ICU4X_CAPI_MANIFEST GET "${_ICU4X_METADATA}" packages ${_IDX} manifest_path)
                    break()
                endif()
            endforeach()
        else()
            find_package(Python3 COMPONENTS Interpreter REQUIRED)
            execute_process(
                COMMAND ${Python3_EXECUTABLE} -c
                    "import json,sys; d=json.loads(sys.stdin.read()); print([p['manifest_path'] for p in d['packages'] if p['name']=='icu_capi'][0])"
                INPUT_VARIABLE _ICU4X_METADATA
                OUTPUT_VARIABLE _ICU4X_CAPI_MANIFEST
                OUTPUT_STRIP_TRAILING_WHITESPACE
            )
        endif()
        if(NOT _ICU4X_CAPI_MANIFEST)
            message(FATAL_ERROR "Failed to locate icu_capi manifest_path from cargo metadata")
        endif()
        get_filename_component(_ICU4X_CAPI_DIR "${_ICU4X_CAPI_MANIFEST}" DIRECTORY)
        set(ICU4X_CPP_INCLUDE_DIR "${_ICU4X_CAPI_DIR}/bindings/cpp")
    endif()

    set(ICU4X_TARGET_DIR "${CMAKE_BINARY_DIR}/icu4x-target")
    set(ICU4X_STATICLIB "${ICU4X_TARGET_DIR}/release/${CMAKE_STATIC_LIBRARY_PREFIX}icu4x_hebrew_bench_ffi${CMAKE_STATIC_LIBRARY_SUFFIX}")
    if(NOT CMAKE_CROSSCOMPILING)
        set(_ICU4X_ENV_CMD ${CMAKE_COMMAND} -E env "RUSTFLAGS=-C target-cpu=native")
    else()
        set(_ICU4X_ENV_CMD "")
    endif()

    add_custom_target(icu4x_hebrew_bench_ffi
        COMMAND ${_ICU4X_ENV_CMD} ${CARGO_EXECUTABLE} build
            --manifest-path "${CMAKE_SOURCE_DIR}/hebrew/icu4x/Cargo.toml"
            --release
            --target-dir "${ICU4X_TARGET_DIR}"
            ${ICU4X_PATCH_ARGS}
        BYPRODUCTS "${ICU4X_STATICLIB}"
        COMMENT "Building ICU4X staticlib (icu4x_hebrew_bench_ffi)"
        VERBATIM
    )

    add_library(icu4x_hebrew_bench STATIC IMPORTED GLOBAL)
    set_target_properties(icu4x_hebrew_bench PROPERTIES
        IMPORTED_LOCATION "${ICU4X_STATICLIB}"
    )
    add_dependencies(icu4x_hebrew_bench icu4x_hebrew_bench_ffi)
endif()

#---------------------------------------------------------------------------
# Hebrew benchmarks
#---------------------------------------------------------------------------

foreach(bench hebrew_bench hebrew_bench_inverse hebrew_bench_monthlength)
    add_executable(${bench} hebrew/${bench}.cpp)
    target_link_libraries(${bench} benchmark::benchmark)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        # Inline every algorithm into the benchmark loops. Clang's default limit
        # leaves the larger ones (ICU, hdate, Reingold, ...) as calls, penalising them.
        target_compile_options(${bench} PRIVATE -mllvm -inline-threshold=10000)
    endif()
endforeach()

if(ENABLE_ICU4X)
    foreach(icu4x_target hebrew_test hebrew_bench hebrew_bench_inverse)
        target_compile_definitions(${icu4x_target} PRIVATE ENABLE_ICU4X)
        target_include_directories(${icu4x_target} PRIVATE "${ICU4X_CPP_INCLUDE_DIR}")
        target_link_libraries(${icu4x_target} icu4x_hebrew_bench)
        if(UNIX AND NOT APPLE)
            target_link_libraries(${icu4x_target} dl pthread m)
        endif()
    endforeach()
endif()

#---------------------------------------------------------------------------
# Code-size probe: measures optimised binary footprint of each algorithm's
# from_rd / to_rd. We compile each algorithm into its own tiny object (only
# the two wrappers, nothing else), then the reporter uses `size` and `nm`
# on the objects.
#---------------------------------------------------------------------------
set(ASMSIZE_STUB_DIR ${CMAKE_BINARY_DIR}/hebrew_asmsize_stubs)
file(MAKE_DIRECTORY ${ASMSIZE_STUB_DIR})

# "<header>|<struct>|<tag>" per algorithm.
set(ASMSIZE_ALGS
    "benjoffe.hpp|hebrew_benjoffe|benjoffe"
    "hdate.hpp|hebrew_hdate|hdate"
    "icu.hpp|hebrew_icu|icu"
    "libhdate.hpp|hebrew_libhdate|libhdate"
    "mushinsky.hpp|hebrew_mushinsky|mushinsky"
    "reingold_dershowitz.hpp|hebrew_reingold|reingold"
    "shapir.hpp|hebrew_shapir|shapir"
    "ydate.hpp|hebrew_ydate|ydate"
)

set(ASMSIZE_STUB_TARGETS "")
set(ASMSIZE_TAGS_INC "")
foreach(entry IN LISTS ASMSIZE_ALGS)
    string(REPLACE "|" ";" parts "${entry}")
    list(GET parts 0 HALG_HEADER)
    list(GET parts 1 HALG_STRUCT)
    list(GET parts 2 HALG_TAG)
    string(APPEND ASMSIZE_TAGS_INC "\"${HALG_TAG}\",\n")

    set(stub_cpp ${ASMSIZE_STUB_DIR}/${HALG_TAG}.cpp)
    configure_file(
        ${CMAKE_SOURCE_DIR}/hebrew/asmsize_stub.cpp.in
        ${stub_cpp}
        @ONLY
    )

    add_library(asmsize_stub_${HALG_TAG} OBJECT ${stub_cpp})
    target_include_directories(asmsize_stub_${HALG_TAG} PRIVATE
        ${CMAKE_SOURCE_DIR})
    set_target_properties(asmsize_stub_${HALG_TAG} PROPERTIES
        POSITION_INDEPENDENT_CODE OFF)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        # Same inlining as the benchmarks; `flatten` in the stub is only one
        # level deep on some Clang versions.
        target_compile_options(asmsize_stub_${HALG_TAG} PRIVATE
            -mllvm -inline-threshold=10000)
    endif()

    # Copy the compiled .o to a known location so the reporter can find it
    # by the simple name "<tag>.o".
    add_custom_command(
        OUTPUT ${ASMSIZE_STUB_DIR}/${HALG_TAG}.o
        COMMAND ${CMAKE_COMMAND} -E copy
            $<TARGET_OBJECTS:asmsize_stub_${HALG_TAG}>
            ${ASMSIZE_STUB_DIR}/${HALG_TAG}.o
        DEPENDS asmsize_stub_${HALG_TAG}
            $<TARGET_OBJECTS:asmsize_stub_${HALG_TAG}>
        COMMAND_EXPAND_LISTS
    )
    list(APPEND ASMSIZE_STUB_TARGETS ${ASMSIZE_STUB_DIR}/${HALG_TAG}.o)
endforeach()

add_custom_target(asmsize_stubs ALL DEPENDS ${ASMSIZE_STUB_TARGETS})

# The reporter's algorithm list, generated from ASMSIZE_ALGS.
# (configure_file only rewrites the .inc when its contents change.)
file(WRITE ${ASMSIZE_STUB_DIR}/asmsize_tags.inc.tmp "${ASMSIZE_TAGS_INC}")
configure_file(${ASMSIZE_STUB_DIR}/asmsize_tags.inc.tmp
               ${ASMSIZE_STUB_DIR}/asmsize_tags.inc COPYONLY)

add_executable(hebrew_asm_size hebrew/hebrew_asm_size.cpp)
add_dependencies(hebrew_asm_size asmsize_stubs)
target_compile_definitions(hebrew_asm_size PRIVATE
    ASMSIZE_STUB_DIR="${ASMSIZE_STUB_DIR}")
target_include_directories(hebrew_asm_size PRIVATE ${ASMSIZE_STUB_DIR})
