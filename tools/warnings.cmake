# Run a strict compiler warning pass over the headers. It writes no file.
#
#   cmake -P tools/warnings.cmake
#
# `just warnings` calls this script. Each test program includes the headers
# of one area, so a syntax-only compile of every test covers all headers.
#
# The compiler is the one that the environment variable CXX names. Without
# CXX, the script uses the first of clang++, g++ and c++ that it finds.
cmake_minimum_required(VERSION 3.15)

get_filename_component(root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)

if(DEFINED ENV{CXX} AND NOT "$ENV{CXX}" STREQUAL "")
    set(compiler "$ENV{CXX}")
else()
    find_program(compiler NAMES clang++ g++ c++)
    if(NOT compiler)
        message(FATAL_ERROR "warnings: no C++ compiler found; set CXX")
    endif()
endif()

file(GLOB tests "${root}/tests/*_test.cpp")
if(NOT tests)
    message(FATAL_ERROR "warnings: no test source in ${root}/tests")
endif()

set(failed 0)
foreach(test IN LISTS tests)
    execute_process(
        COMMAND "${compiler}" -std=c++17 -Wall -Wextra -Wpedantic -Werror
                -fsyntax-only
                -I "${root}/plugin" -I "${root}/dsp" -I "${root}/tests"
                "${test}"
        RESULT_VARIABLE result
    )
    if(NOT result EQUAL 0)
        set(failed 1)
    endif()
endforeach()

if(failed)
    message(FATAL_ERROR "warnings: the compiler reported a problem")
endif()
