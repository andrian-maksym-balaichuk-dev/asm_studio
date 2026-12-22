![AsmStudio — compiler tools](cover.svg)

**Watch a program change as you optimize it.** Write assembly-like text or build a program with the C++ API, then inspect the IR, optimize it, run it and draw its control flow, from a terminal or a browser.

[Quick start](#quick-start) · [CLI](#cli) · [Assembly](#assembly) · [C++ API](#c-api) · [Web](#web) · [Modules](#modules)

## Quick start

Needs CMake 3.25+ and a C++23 compiler (GCC 14+, Clang 19+ with libstdc++, Apple Clang 16+ or MSVC 19.38+).

```bash
cmake --workflow --preset debug        # configure, build, test
./cmake-build-debug/apps/asmstudio run examples/sum_loop.asm
```

GoogleTest is downloaded on the first configure if it is not installed.

## CLI

```text
asmstudio <run|ir|asm|cfg|explain> <file|-> [options]
  --opt none|basic|aggressive  optimize first (default: none)
  --target pseudo|arm64        output of `asm` (default: pseudo)
  --function NAME              function to `run` (default: main)
  --trace                      print every step of `run`
```

```bash
asmstudio ir examples/gcd.asm --opt aggressive
asmstudio cfg examples/gcd.asm | dot -Tsvg > gcd.svg
echo "ret 7" | asmstudio run -
```

Exit codes: 0 success, 1 input or run error, 2 wrong usage. Input is limited to 64 KiB, 256 instructions, 64 labels and 100 000 executed steps.

## Assembly

Registers `r0`–`r15` hold signed 64-bit integers, start at zero and wrap on overflow.

| Instruction | Meaning |
|---|---|
| `mov r, x` | copy `x` (register or integer) |
| `add` `sub` `mul` `div` `r, x` | `r = r op x` |
| `cmp a, b` | remember `a` and `b` |
| `je` `jne` `jl` `jle` `jg` `jge` `label` | jump on the last `cmp` |
| `jmp label` | jump |
| `ret [x]` | return `x`, or `r0` |

`call`, `push`, `pop`, `load` and `store` are not supported yet: the simulator has no memory or shared registers.

## C++ API

```cpp
#include <asmstudio/dsl/Program.h>
#include <asmstudio/engine/Session.h>

#include <print>

int main()
{
	using namespace asmstudio;

	Program program{ "demo" };
	Function& main{ program.CreateFunction("main") };
	Variable& total{ main.CreateInt64("total", 0) };
	main.Assign(total, Add(Expr(total), Expr(std::int64_t{ 42 })));
	main.Return(Expr(total));

	auto module{ program.Build() };
	if (!module)
	{
		std::print("{}", module.error().ToString());
		return 1;
	}
	engine::Session session{ std::move(*module) };
	session.Optimize(OptimizationLevel::Aggressive);
	const auto result{ session.Run("main") };
	if (!result)
	{
		std::println("error: {}", SimErrorName(result.error()));
		return 1;
	}
	std::println("{}", engine::ValueText(result->value)); // 42
}
```

A longer version with a loop is in [apps/demo/main.cpp](apps/demo/main.cpp). After installing:

```cmake
find_package(asmstudio CONFIG REQUIRED)
target_link_libraries(my_target PRIVATE asmstudio::asmstudio)
```

## Web

Needs Emscripten and Node 22+.

```bash
emcmake cmake --preset wasm && cmake --build --preset wasm
cd web && npm ci && npm run dev
```

## Modules

Each module is its own library. Only `cli` and `apps/` do input or output.

| Module | Contents | Depends on |
|---|---|---|
| `support` | diagnostics, ids, types | |
| `ir` | the shared intermediate representation | `support` |
| `dsl` | C++ builder and its lowering | `ir` |
| `text` | lexer, parser and lowering of assembly text | `ir` |
| `opt` | optimization passes | `ir` |
| `sim` | step simulator | `ir` |
| `emit` | pseudo and ARM64 listings | `ir` |
| `analysis` | explain text and DOT graphs | `ir` |
| `engine` | `Session`, the one entry point for user interfaces | `opt` `sim` `emit` `analysis` `text` |
| `cli` | command line | `engine` |

## Development

| Preset | What it does |
|---|---|
| `debug` | build and test |
| `asan` | tests under AddressSanitizer and UBSan |
| `tidy` | clang-tidy, then tests |
| `release` | optimized build |

Run one with `cmake --workflow --preset <name>`. On macOS, Homebrew LLVM can hang under ASan; use `CXX=/usr/bin/clang++` with `CXXFLAGS` and `LDFLAGS` unset. Packaging: `conan create . --build=missing -s compiler.cppstd=23`.

See [CONTRIBUTING.md](CONTRIBUTING.md). MIT license, see [LICENSE](LICENSE).
