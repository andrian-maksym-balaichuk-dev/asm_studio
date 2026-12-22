# Agent notes

C++23 compiler playground: library modules, CLI, web UI. CMake 3.25+, GoogleTest, Conan 2.

## Layout

- `include/asmstudio/<module>/`, `src/<module>/`: one static library per module, listed in `src/CMakeLists.txt`.
- Dependency order: support, ir, then dsl/text/lang/opt/sim/emit/analysis, then engine, then cli.
- Only `cli` and `apps/` may do input or output. User interfaces talk to `engine::Session`.
- `apps/`: thin executables (`cli`, `demo`, `wasm`). `web/`: Vite front end over the WASM module.
- `tests/<module>/<Unit>Test.cpp`, `benchmarks/`, `examples/*.{asm,mc}`.

## Commands

```bash
cmake --workflow --preset debug   # configure, build, test
```

Swap `debug` for `asan` (memory and UB errors) or `tidy` (static analysis).
`release` builds without tests. One test: `ctest --preset debug -R TextLowering`.
Set `CXX` before the first configure to choose a compiler.
On macOS, Homebrew LLVM 21 can hang at startup under ASan; use
`CXX=/usr/bin/clang++` with `CXXFLAGS` and `LDFLAGS` unset for `asan`.

## Code rules

- Public API lives in namespace `asmstudio`; internals in `asmstudio::detail`.
- Warnings are errors in every preset. Fix the cause; a `NOLINT` needs the check name and a reason.
- Style is in the `cpp-code` skill: PascalCase, tabs, Allman braces. Format with `.clang-format`.
- Every behaviour change comes with a test.

## Boundaries

- Ask before changing public API, adding a dependency, or editing the license.
- A new dependency goes in both `conanfile.py` and `cmake/asmstudioConfig.cmake.in` (`find_dependency`).
- The exported name `asmstudio::asmstudio` is the contract with consumers.
- Do not commit, push or release unless asked.

## Checks

Before done: `debug`, `asan` and `tidy` presets and `clang-format --dry-run --Werror` on `*.h` and `*.cpp`. Packaging changes: `conan create . --build=missing`.

## Agent skills (rule)

Use the [cpp-skills](https://github.com/andrian-maksym-balaichuk-dev/cpp-skills) set for work in this repository. Claude Code enables it from `.claude/settings.json`; Codex and Copilot users install it from that link. Do not add local copies of its skills.

- Do not guess APIs, flags or results: check, or say you don't know.
- Ask when the answer changes what you build. Ask before subagents or repo-wide work.
- Follow this repository's style and rules first; they win over skill defaults.
- Load only the skill the task needs; none for trivial changes.

Web: `emcmake cmake --preset wasm && cmake --build --preset wasm`, then `npm ci && npm run dev` in `web/`.

`.github/workflows/pages.yml` only publishes `web/` to GitHub Pages; tests run locally with the presets.
Headers carry Doxygen blocks on every type and function.
