if(EMSCRIPTEN)
    add_executable(asmstudio_wasm wasm/main.cpp)
    target_link_libraries(asmstudio_wasm PRIVATE asmstudio::engine)
    target_link_options(asmstudio_wasm PRIVATE
        --bind -sMODULARIZE=1 -sEXPORT_ES6=1 -sENVIRONMENT=web,node -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=1048576)
    set_target_properties(asmstudio_wasm PROPERTIES
        OUTPUT_NAME asmstudio
        RUNTIME_OUTPUT_DIRECTORY "${PROJECT_SOURCE_DIR}/web/src/wasm")
    asmstudio_configure_target(asmstudio_wasm)
    return()
endif()

add_executable(asmstudio_app cli/main.cpp)
set_target_properties(asmstudio_app PROPERTIES OUTPUT_NAME asmstudio)
target_link_libraries(asmstudio_app PRIVATE asmstudio::cli)
asmstudio_configure_target(asmstudio_app)
install(TARGETS asmstudio_app)

add_executable(asmstudio_demo demo/main.cpp)
target_link_libraries(asmstudio_demo PRIVATE asmstudio::asmstudio)
asmstudio_configure_target(asmstudio_demo)
