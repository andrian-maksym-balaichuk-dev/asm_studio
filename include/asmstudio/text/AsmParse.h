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
	/**
	 * @brief A string literal as a template argument, so assembly can be checked at compile time.
	 *
	 * @tparam N Length including the terminator.
	 */
	template <std::size_t N>
	struct FixedString
	{
		char data[N]{};

		/**
		 * @brief Copies a string literal.
		 *
		 * @param s Literal to copy.
		 */
		constexpr FixedString(const char (&s)[N]) noexcept
		{
			std::copy(s, s + N, data);
		}

		/**
		 * @brief Gives the text without the terminator.
		 *
		 * @return A view into this object.
		 */
		[[nodiscard]] constexpr std::string_view View() const noexcept
		{
			return { data, N - 1 };
		}
	};

	// NOLINTEND(*-avoid-c-arrays, *-array-to-pointer-decay)

	/**
	 * @brief Parses assembly at compile time, for use with static_assert(program.Ok()).
	 *
	 * @tparam Src Assembly text.
	 * @return The parsed program.
	 */
	template <FixedString Src>
	[[nodiscard]] consteval text::ParsedProgram ParseAsm() noexcept
	{
		return text::Parse(Src.View());
	}

	/**
	 * @brief Parses assembly at run time.
	 *
	 * @param src Text the result views into.
	 * @return The parsed program.
	 */
	[[nodiscard]] inline text::ParsedProgram ParseAsmRuntime(std::string_view src)
	{
		return text::Parse(src);
	}
} // namespace asmstudio
