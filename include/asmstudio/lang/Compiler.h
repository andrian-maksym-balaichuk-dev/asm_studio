#pragma once

#include <asmstudio/support/Diagnostic.h>

#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <vector>

namespace asmstudio::lang
{
	/**
	 * @brief First memory word of the call frames; `mem[i]` in a program is meant for the words below it.
	 */
	inline constexpr std::int64_t FrameBase{ 512 };

	/**
	 * @brief Assembly produced from a program.
	 */
	struct Compiled
	{
		std::string assembly;
		std::vector<std::uint32_t> lines; /**< source line of each assembly line; 0 for start-up code */
	};

	/**
	 * @brief Checks whether text is a program of this language rather than assembly.
	 *
	 * @param source Text to look at.
	 * @return True if its first line of code starts with "fn ".
	 */
	[[nodiscard]] bool IsProgram(std::string_view source) noexcept;

	/**
	 * @brief Compiles a program to assembly that text::Lower() accepts.
	 *
	 * Functions take and return int64. Statements are `let x = e;`, `x = e;`, `mem[e] = e;`, `if (c) {} else {}`,
	 * `while (c) {}`, `return e;` and calls. Execution starts at `fn main()`. Comments start with `//`.
	 * Variables live in memory, so recursion works; it ends with "address out of bounds" when memory is full.
	 *
	 * @param source Program text.
	 * @return The assembly, or the first problem found.
	 */
	[[nodiscard]] std::expected<Compiled, DiagnosticBag> Compile(std::string_view source);
} // namespace asmstudio::lang
