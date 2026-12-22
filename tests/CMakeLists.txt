include(GoogleTest)

find_package(GTest CONFIG QUIET)
if(NOT GTest_FOUND)
    include(FetchContent)
    message(STATUS "GTest was not found. Fetching GoogleTest v1.17.0.")
    set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.zip
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        SYSTEM
    )
    FetchContent_MakeAvailable(googletest)
endif()

# One binary per <Unit>Test.cpp; a new file is picked up on the next build.
file(GLOB_RECURSE test_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*Test.cpp")
set(test_targets)
foreach(test_source IN LISTS test_sources)
    get_filename_component(test_name ${test_source} NAME_WE)
    add_executable(${test_name} ${test_source})
    target_link_libraries(${test_name} PRIVATE asmstudio::asmstudio asmstudio::cli GTest::gtest_main)
    asmstudio_configure_target(${test_name})
    target_compile_definitions(${test_name} PRIVATE ASMSTUDIO_EXAMPLES="${PROJECT_SOURCE_DIR}/examples")
    gtest_discover_tests(${test_name} TEST_PREFIX "asmstudio." DISCOVERY_TIMEOUT 60)
    list(APPEND test_targets ${test_name})
endforeach()

if(ASMSTUDIO_ENABLE_COVERAGE)
    find_program(ASMSTUDIO_LLVM_PROFDATA llvm-profdata HINTS /opt/homebrew/opt/llvm/bin REQUIRED)
    find_program(ASMSTUDIO_LLVM_COV llvm-cov HINTS /opt/homebrew/opt/llvm/bin REQUIRED)

    set(coverage_objects)
    foreach(test_target IN LISTS test_targets)
        list(APPEND coverage_objects -object $<TARGET_FILE:${test_target}>)
    endforeach()

    set(coverage_dir "${PROJECT_BINARY_DIR}/coverage")
    add_custom_target(asmstudio_coverage
        COMMAND ${CMAKE_COMMAND} -E rm -rf ${coverage_dir}
        COMMAND ${CMAKE_COMMAND} -E env LLVM_PROFILE_FILE=${coverage_dir}/%p.profraw
                ${CMAKE_CTEST_COMMAND} --output-on-failure --test-dir ${PROJECT_BINARY_DIR}
        COMMAND ${ASMSTUDIO_LLVM_PROFDATA} merge -sparse ${coverage_dir}/*.profraw -o ${coverage_dir}/tests.profdata
        # llvm-cov takes the first binary positionally and the rest as -object.
        COMMAND ${ASMSTUDIO_LLVM_COV} report ${coverage_objects} -instr-profile=${coverage_dir}/tests.profdata
                -ignore-filename-regex=/_deps/ -ignore-filename-regex=/tests/
        DEPENDS ${test_targets}
    )
endif()
