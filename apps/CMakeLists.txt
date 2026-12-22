add_executable(asmstudio_app cli/main.cpp)
set_target_properties(asmstudio_app PROPERTIES OUTPUT_NAME asmstudio)
target_link_libraries(asmstudio_app PRIVATE asmstudio::cli)
asmstudio_configure_target(asmstudio_app)

add_executable(asmstudio_demo demo/main.cpp)
target_link_libraries(asmstudio_demo PRIVATE asmstudio::asmstudio)
asmstudio_configure_target(asmstudio_demo)
