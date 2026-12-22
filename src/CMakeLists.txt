# Listed in dependency order. A module links only what it includes.
asmstudio_add_module(support SOURCES support/Diagnostic.cpp)
asmstudio_add_module(ir SOURCES ir/Liveness.cpp ir/Module.cpp DEPENDS support)
asmstudio_add_module(dsl
    SOURCES dsl/Function.cpp dsl/Lowering.cpp dsl/Program.cpp dsl/Variable.cpp
    DEPENDS ir)
asmstudio_add_module(opt
    SOURCES
        opt/ConstantFoldingPass.cpp
        opt/CopyPropagationPass.cpp
        opt/DeadCodeEliminationPass.cpp
        opt/JumpSimplificationPass.cpp
        opt/Optimizer.cpp
        opt/UnreachableBlockEliminationPass.cpp
    DEPENDS ir)
asmstudio_add_module(sim SOURCES sim/Simulator.cpp DEPENDS ir)
asmstudio_add_module(emit SOURCES emit/Arm64Emitter.cpp emit/NativeEmitter.cpp emit/PseudoEmitter.cpp DEPENDS ir)
asmstudio_add_module(analysis SOURCES analysis/CfgDot.cpp analysis/Explain.cpp DEPENDS ir)
asmstudio_add_module(text SOURCES text/Lowering.cpp DEPENDS ir)
asmstudio_add_module(lang SOURCES lang/Compiler.cpp DEPENDS support)
asmstudio_add_module(engine SOURCES engine/Session.cpp DEPENDS opt sim emit analysis text lang)
asmstudio_add_module(cli SOURCES cli/Cli.cpp cli/ConsoleRenderer.cpp DEPENDS engine)

add_library(asmstudio INTERFACE)
add_library(asmstudio::asmstudio ALIAS asmstudio)
target_link_libraries(asmstudio INTERFACE
    asmstudio::dsl asmstudio::engine)
