![AsmStudio — compiler tools](cover.svg)

**A compiler you can look inside.** Write assembly, a small C-like language or C++ builder code, then step through it, watch each optimization pass, draw its control flow and get ARM64 or x86-64 that runs, from a terminal or a browser.

**[Try it in your browser →](https://andrian-maksym-balaichuk-dev.github.io/asm_studio/)**

[Quick start](#quick-start) · [CLI](#cli) · [Assembly](#assembly) · [Language](#language) · [Native code](#native-code) · [C++ API](#c-api) · [Web](#web) · [Modules](#modules)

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
  --target pseudo|arm64|x86-64 output of `asm` (default: pseudo)
  --function NAME              function to `run` (default: main)
  --trace                      print every step of `run`
```

```bash
asmstudio ir examples/gcd.asm --opt aggressive
asmstudio cfg examples/gcd.asm | dot -Tsvg > gcd.svg
echo "ret 7" | asmstudio run -
```

Exit codes: 0 success, 1 input or run error, 2 wrong usage. Input is limited to 64 KiB, 2048 instructions, 256 labels and 100 000 executed steps. A file is compiled from the [language](#language) when its first line of code starts with `fn `.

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

| `call label` | run a subroutine; its `ret` comes back |
| `push x`, `pop r` | a stack of up to 1024 values |
| `load r, a`, `store a, x` | memory words 0 to 1023, zero at start |

Registers, stack and memory are shared between a subroutine and its caller, as on real hardware. In a program that uses `call`, `ret x` puts `x` in `r0` before returning. A bad address or an empty `pop` stops the run.

## Language

```c
fn fib(n) {
    if (n < 2) { return n; }
    return fib(n - 1) + fib(n - 2);
}

fn main() {
    return fib(12);
}
```

Every value is a 64-bit integer. A `let` belongs to its whole function, so a name can be declared once in it. Statements are `let`, assignment, `mem[i] = x`, `if`/`else`, `while`, `return` and calls; operators are `+ - * / %`, and conditions compare with `== != < <= > >=`. It compiles to the assembly above: variables live in call frames from word 512 up. `mem` is meant for the words below; writing higher overwrites variables.

## Native code

`asm --target arm64` and `--target x86-64` write a whole function, `int asmstudio_run(int64_t* result)`, with registers allocated by graph coloring. It assembles with `clang` or `gcc` and returns 0, or 1 to 4 for division by zero, empty pop, bad address and stack overflow. It has no step limit. The tests compile it and compare it with the simulator.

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
| `lang` | compiler from the C-like language to assembly | `support` |
| `opt` | optimization passes | `ir` |
| `sim` | step simulator | `ir` |
| `emit` | pseudo listing and native ARM64 and x86-64 | `ir` |
| `analysis` | explain text and DOT graphs | `ir` |
| `engine` | `Session`, the one entry point for user interfaces | `opt` `sim` `emit` `analysis` `text` `lang` |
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
