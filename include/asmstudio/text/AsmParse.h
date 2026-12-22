#pragma once

#include <asmstudio/text/AsmProgram.h>
#include <asmstudio/text/Parser.h>

#include <algorithm>
#include <cstddef>
#include <string_view>

namespace asmstudio
{
	// A string literal wrapper, so assembly text can be a template argument and be checked at compile time.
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
	// ParseAsm<Src>() — consteval: validates embedded assembly at compile time.
	//
	// Usage:
	//   constexpr auto prog = ParseAsm<R"(
	//       mov r0, 0
	//       add r0, 1
	//       ret
	//   )">();
	//   static_assert(prog.Ok());
	//   static_assert(prog.InstructionCount() == 3);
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
