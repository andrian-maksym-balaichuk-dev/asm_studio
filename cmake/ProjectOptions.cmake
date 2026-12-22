include_guard(GLOBAL)

# Directory-wide on purpose: a fetched GoogleTest must be instrumented too.
if(ASMSTUDIO_ENABLE_SANITIZERS)
    if(MSVC)
        add_compile_options(/fsanitize=address)
    else()
        add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
        add_link_options(-fsanitize=address,undefined)
    endif()
endif()

if(ASMSTUDIO_ENABLE_CLANG_TIDY)
    find_program(ASMSTUDIO_CLANG_TIDY NAMES clang-tidy-19 clang-tidy HINTS /opt/homebrew/opt/llvm/bin REQUIRED)
endif()

if(ASMSTUDIO_ENABLE_COVERAGE)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        message(FATAL_ERROR "ASMSTUDIO_ENABLE_COVERAGE requires Clang/LLVM tools.")
    endif()
    add_compile_options(-fprofile-instr-generate -fcoverage-mapping)
    add_link_options(-fprofile-instr-generate)
endif()

# Call on every target this project owns. The flags never reach consumers.
function(asmstudio_configure_target target_name)
    if(MSVC)
        target_compile_options(${target_name} PRIVATE
            /W4 /permissive- $<$<BOOL:${ASMSTUDIO_WARNINGS_AS_ERRORS}>:/WX>)
    else()
        target_compile_options(${target_name} PRIVATE
            -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion
            -Wswitch-enum -Wnon-virtual-dtor -Wold-style-cast -Wimplicit-fallthrough
            $<$<BOOL:${ASMSTUDIO_WARNINGS_AS_ERRORS}>:-Werror>)
    endif()
    if(ASMSTUDIO_ENABLE_CLANG_TIDY)
        set_target_properties(${target_name} PROPERTIES CXX_CLANG_TIDY "${ASMSTUDIO_CLANG_TIDY}")
    endif()
endfunction()

# One static library per module: asmstudio_add_module(<name> SOURCES <files> DEPENDS <modules>)
function(asmstudio_add_module name)
    cmake_parse_arguments(MODULE "" "" "SOURCES;DEPENDS" ${ARGN})
    set(target asmstudio_${name})
    add_library(${target} ${MODULE_SOURCES})
    add_library(asmstudio::${name} ALIAS ${target})
    target_include_directories(${target}
        PUBLIC
            $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
            $<INSTALL_INTERFACE:include>
    )
    foreach(dependency IN LISTS MODULE_DEPENDS)
        target_link_libraries(${target} PUBLIC asmstudio::${dependency})
    endforeach()
    target_compile_features(${target} PUBLIC cxx_std_23)
    # shortcut: exports every symbol from a Windows DLL; switch to generate_export_header for a stable ABI.
    set_target_properties(${target} PROPERTIES EXPORT_NAME ${name} WINDOWS_EXPORT_ALL_SYMBOLS ON)
    asmstudio_configure_target(${target})
    set_property(GLOBAL APPEND PROPERTY ASMSTUDIO_MODULE_TARGETS ${target})
endfunction()
