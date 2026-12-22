#pragma once

#include <asmstudio/text/AsmProgram.h>
#include <asmstudio/text/Parser.h>

#include <algorithm>
#include <cstddef>
#include <string_view>

namespace asmstudio
{
	// in c++20 and later, we can use a fixed-size string literal wrapper to allow passing string literals as non-type
	// template parameters to parseAsm<Src>() for compile-time parsing and validation of embedded assembly code.
	// NOLINTBEGIN(*-avoid-c-arrays, *-array-to-pointer-decay): a string literal template argument is a C array.
	template <std::size_t N>
	struct FixedString
	{
		char data[N]{};

		constexpr FixedString(const char (&s)[N]) noexcept
		{
			std::copy(s, s + N, data);
		}

		[[nodiscard]] constexpr std::string_view View() const noexcept
		{
			return { data, N - 1 };
		}
	};

	// NOLINTEND(*-avoid-c-arrays, *-array-to-pointer-decay)

	// ---------------------------------------------------------------------------
	// parseAsm<Src>() — consteval: validates embedded assembly at compile time.
	//
	// Usage:
	//   constexpr auto prog = parseAsm<R"(
	//       mov r0, 0
	//       add r0, 1
	//       ret
	//   )">();
	//   static_assert(prog.ok());
	//   static_assert(prog.instructionCount() == 3);
	template <FixedString Src>
	[[nodiscard]] consteval text::ParsedProgram ParseAsm() noexcept
	{
		return text::Parse(Src.View());
	}

	[[nodiscard]] inline text::ParsedProgram ParseAsmRuntime(std::string_view src)
	{
		return text::Parse(src);
	}
} // namespace asmstudio
