#pragma once

#include <cstdint>
#include <string_view>

namespace asmstudio::text
{
	/**
	 * @brief Class of a token.
	 */
	enum class TokenKind : std::uint8_t
	{
		Label,     /**< identifier followed by ':' */
		Mnemonic,  /**< known instruction word (mov, add, …) */
		Register,  /**< r0–r15 */
		Immediate, /**< integer literal */
		Comma,     /**< ',' */
		Colon,     /**< ':' */
		Newline,   /**< '\n' */
		Comment,   /**< '; ...' to end of line */
		Unknown,   /**< any other identifier / token */
		Eof,       /**< end of input */
		Error,     /**< lexer error */
	};

	/**
	 * @brief A token. text views into the source; line and col count from 1.
	 */
	struct Token
	{
		TokenKind kind{ TokenKind::Eof };
		std::string_view text;
		std::uint32_t line{};
		std::uint32_t col{};
	};
} // namespace asmstudio::text
