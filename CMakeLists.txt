cmake_minimum_required(VERSION 3.25)

project(
    asmstudio
    VERSION 0.1.0
    DESCRIPTION "Compiler playground: build or parse a program, optimize, simulate and inspect its IR."
    LANGUAGES CXX
)

set_property(GLOBAL PROPERTY USE_FOLDERS ON)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Everything except the library is off when another project adds asmstudio as a subdirectory.
option(BUILD_SHARED_LIBS "Build asmstudio as a shared library." OFF)
option(BUILD_TESTING "Enable testing for this project." ${PROJECT_IS_TOP_LEVEL})
option(ASMSTUDIO_BUILD_APPS "Build the asmstudio executables." ${PROJECT_IS_TOP_LEVEL})
option(ASMSTUDIO_BUILD_TESTS "Build the asmstudio test suite." ${PROJECT_IS_TOP_LEVEL})
option(ASMSTUDIO_BUILD_BENCHMARKS "Build the asmstudio benchmarks." ${PROJECT_IS_TOP_LEVEL})
option(ASMSTUDIO_WARNINGS_AS_ERRORS "Treat warnings as errors in asmstudio's own targets." OFF)
option(ASMSTUDIO_ENABLE_SANITIZERS "Build with AddressSanitizer and UBSan." OFF)
option(ASMSTUDIO_ENABLE_CLANG_TIDY "Run clang-tidy on asmstudio's own targets." OFF)
option(ASMSTUDIO_ENABLE_COVERAGE "Add the asmstudio_coverage target (Clang only)." OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(ProjectOptions)

add_subdirectory(src)
include(Install)

if(ASMSTUDIO_BUILD_APPS)
    add_subdirectory(apps)
endif()

if(ASMSTUDIO_BUILD_TESTS AND BUILD_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()

if(ASMSTUDIO_BUILD_BENCHMARKS)
    add_subdirectory(benchmarks)
endif()
