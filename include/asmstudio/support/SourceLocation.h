#pragma once

#include <cstdint>
#include <string_view>

namespace asmstudio
{
	/**
	 * @brief A point in a source file. file does not own its text.
	 */
	struct SourceLocation
	{
		std::uint32_t line{};
		std::uint32_t col{};
		std::string_view file;
	};

	/**
	 * @brief A span of one source line; line and col count from 1.
	 */
	struct SourceRange
	{
		std::uint32_t line{};
		std::uint32_t col{};
		std::uint32_t length{};
	};
} // namespace asmstudio
