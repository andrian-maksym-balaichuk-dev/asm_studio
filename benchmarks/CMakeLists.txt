add_executable(asmstudio_benchmarks OptimizerBenchmarks.cpp)
target_link_libraries(asmstudio_benchmarks PRIVATE asmstudio::asmstudio)
asmstudio_configure_target(asmstudio_benchmarks)
# shortcut: optimizes the benchmark file only; use the release preset to time the library itself.
if(NOT MSVC)
    target_compile_options(asmstudio_benchmarks PRIVATE -O3)
endif()

add_custom_target(asmstudio_run_benchmarks
    COMMAND asmstudio_benchmarks
    USES_TERMINAL
)
