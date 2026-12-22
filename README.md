![AsmStudio — compiler tools](cover.svg)

**Watch a program change as you optimize it.** Write a small program with the C++ API or parse assembly-like text. Both inputs produce the same intermediate representation (IR), so you can inspect and simulate the same program before and after each pass.

[Example](#example) · [Build](#build) · [Tests](#tests) · [Architecture](#high-level-architecture)

## Try a compiler experiment

1. Build the [sum loop](#example) and inspect its control flow.
2. Run an optimization pass and compare the emitted instructions or DOT graphs.
3. Simulate both versions and compare the result. A shorter instruction listing alone cannot tell you whether the transformation preserved behavior.

## Non-Goals

- A full production assembler
- A full optimizing compiler
- A complete CPU emulator
- A backend with ABI-complete code generation

AsmStudio is intentionally focused. It prefers clarity and extensibility over feature volume.

## What It Can Do

- Build programs through an OOP DSL with variables, expressions, loops, branches, returns, and calls
- Parse assembly-like text through `asm_parse_runtime(...)`
- Parse assembly-like text at compile time in C++20+ through `asm_parse<"...">()`
- Lower high-level program structure into IR
- Run optimization passes such as constant folding, dead code elimination, jump simplification, and unreachable block elimination
- Print pseudo assembly
- Emit ARM64 `asm volatile(...)` text
- Simulate IR execution
- Explain function structure in readable text
- Export control-flow graphs as DOT

## High-Level Architecture

The codebase is organized around a small set of responsibilities:

- `include/asmstudio/api`
  Defines the user-facing DSL for building programs and functions.
- `include/asmstudio/parser`
  Defines tokenization and parsing for the assembly-like syntax.
- `include/asmstudio/ir`
  Defines the shared intermediate representation used by the rest of the system.
- `src/lowering`
  Translates API-built programs into IR.
- `src/optimizer`
  Runs IR transformation passes.
- `src/simulator`
  Executes IR in a lightweight runtime model.
- `src/backend`
  Produces pseudo assembly and ARM64 inline-assembly text.
- `src/explain`
  Produces human-readable summaries of IR structure.
- `src/visualization`
  Produces DOT graph output.

This is the central design decision in the repository: the IR is the product boundary. Parsing, optimization, simulation, explanation, and visualization all meet there.

## Design Principles

- Single responsibility where it matters: IR objects own IR behavior, tooling layers consume it.
- Pragmatic SOLID: avoid abstraction for its own sake, but remove duplicated knowledge aggressively.
- Inspectability first: if a transformation exists, there should be a straightforward way to observe it.
- Portable modern C++: the project supports C++17, C++20, and C++23 configurations.
- Testable components: most subsystems can be exercised directly without going through the demo executable.

## Example

```cpp
#include <asmstudio/asmstudio.hpp>

int main()
{
    asmstudio::Program program{ "demo" };

    auto& sumFunction{ program.createFunction("sum") };
    auto& index{ sumFunction.createInt("i", 0) };
    auto& total{ sumFunction.createInt("total", 0) };

    sumFunction.assign(index, asmstudio::expr(int64_t(0)));
    sumFunction.assign(total, asmstudio::expr(int64_t(0)));

    sumFunction.whileLoop(index < int64_t(10), [&] {
        sumFunction.assign(total, asmstudio::add(asmstudio::expr(total), asmstudio::expr(index)));
        sumFunction.assign(index, asmstudio::add(asmstudio::expr(index), asmstudio::expr(int64_t(1))));
    });

    sumFunction.ret(asmstudio::expr(total));

    program.build();
    program.optimize(asmstudio::OptimizationLevel::Aggressive);
    program.showAssembly();
    program.simulate("sum");
}
```

## Build

Requirements:

- CMake 3.20+
- A C++ compiler with C++17 support or newer

Default build:

```bash
cmake -S . -B cmake-build-debug -DCMAKE_BUILD_TYPE=Debug
cmake --build cmake-build-debug
```

Run the demo:

```bash
./cmake-build-debug/asm_studio
```

Choose the language standard explicitly:

```bash
cmake -S . -B build-cpp20 -DCMAKE_BUILD_TYPE=Debug -DASM_CXX_STANDARD=20
cmake --build build-cpp20
```

Supported values:

- `17`
- `20`
- `23`

## Tests

The repository includes focused GoogleTest binaries and an aggregate test binary.

```bash
ctest --test-dir cmake-build-debug --output-on-failure
```

If GoogleTest is not already available, CMake fetches it during configuration.

## Demo Coverage

The main demo in [src/main.cpp](/Users/andrian/mycode/asm_studio/src/main.cpp) shows the intended workflow:

- build functions with the OOP DSL
- lower to IR
- optimize the IR
- print pseudo assembly
- simulate execution
- explain structure
- print CFG output
- parse assembly text at compile time or runtime depending on the language standard

## Current Status

The project already has a strong core pipeline and a substantial automated test suite, but it is still an evolving codebase.

Current strengths:

- clear API surface
- shared IR model
- test coverage across parser, IR, optimizer, tooling, and simulator
- multiple inspection surfaces for the same program

Areas still open for improvement:

- richer assembly grammar
- stronger backend realism
- broader optimization coverage
- deeper simulation semantics
- cleaner coverage tooling and reporting

## Roadmap Direction

Good next steps for the repository are:

- add more expression and type coverage in lowering
- expand optimizer pass sophistication
- improve module-level examples and documentation
- make backend emission more ABI-aware
- add richer diagnostics around invalid programs
