#pragma once

#include <asmstudio/text/Token.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <string_view>

namespace asmstudio::text
{
	inline constexpr std::array<std::string_view, 19> KnownMnemonics = { "mov",  "add", "sub",  "mul",  "div",
		                                                                 "cmp",  "jmp", "je",   "jne",  "jl",
		                                                                 "jg",   "jle", "jge",  "push", "pop",
		                                                                 "call", "ret", "load", "store" };

	[[nodiscard]] constexpr bool IsMnemonic(std::string_view word) noexcept
	{
		return std::ranges::any_of(KnownMnemonics, [word](const std::string_view mnemonic) { return mnemonic == word; });
	}

	[[nodiscard]] constexpr bool IsRegister(std::string_view word) noexcept
	{
		if (word.size() < 2 || word[0] != 'r')
		{
			return false;
		}
		for (std::size_t i = 1; i < word.size(); ++i)
		{
			if (word[i] < '0' || word[i] > '9')
			{
				return false;
			}
		}

		std::size_t num = 0;
		for (std::size_t i = 1; i < word.size(); ++i) { num = (num * 10) + static_cast<std::size_t>(word[i] - '0'); }

		return num <= 15;
	}

	class Lexer
	{
	public:
		[[nodiscard]] constexpr explicit Lexer(std::string_view source) noexcept : m_src{ source } {}

		[[nodiscard]] constexpr Token Next() noexcept
		{
			SkipWhitespace();

			if (m_pos >= m_src.size())
			{
				return MakeToken(TokenKind::Eof, {});
			}

			const char currentCharacter{ m_src[m_pos] };

			if (currentCharacter == '\n')
			{
				Token token{ MakeToken(TokenKind::Newline, m_src.substr(m_pos, 1)) };
				++m_pos;
				++m_line;
				m_col = 1;
				return token;
			}

			if (currentCharacter == ',')
			{
				return Advance(TokenKind::Comma);
			}

			if (currentCharacter == ':')
			{
				return Advance(TokenKind::Colon);
			}

			if (currentCharacter == ';')
			{
				const std::size_t startPosition{ m_pos };

				while (m_pos < m_src.size() && m_src[m_pos] != '\n') { ++m_pos; }

				return MakeToken(TokenKind::Comment, m_src.substr(startPosition, m_pos - startPosition));
			}

			if (currentCharacter == '-' || (currentCharacter >= '0' && currentCharacter <= '9'))
			{
				return LexNumber();
			}

			if (IsAlpha(currentCharacter) || currentCharacter == '_')
			{
				return LexWord();
			}

			return Advance(TokenKind::Error);
		}

		[[nodiscard]] constexpr std::uint32_t Line() const noexcept
		{
			return m_line;
		}
		[[nodiscard]] constexpr std::uint32_t Col() const noexcept
		{
			return m_col;
		}

	private:
		[[nodiscard]] static constexpr bool IsAlpha(char c) noexcept
		{
			return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
		}
		[[nodiscard]] static constexpr bool IsAlNum(char c) noexcept
		{
			return IsAlpha(c) || (c >= '0' && c <= '9');
		}

		constexpr void SkipWhitespace() noexcept
		{
			while (m_pos < m_src.size())
			{
				const char currentCharacter{ m_src[m_pos] };

				if (currentCharacter == ' ' || currentCharacter == '\t' || currentCharacter == '\r')
				{
					++m_pos;
					++m_col;
				}
				else
				{
					break;
				}
			}
		}

		[[nodiscard]] constexpr Token MakeToken(const TokenKind kind, std::string_view text) const noexcept
		{
			return Token{ .kind = kind, .text = text, .line = m_line, .col = m_col };
		}

		[[nodiscard]] constexpr Token Advance(TokenKind kind) noexcept
		{
			Token token{ MakeToken(kind, m_src.substr(m_pos, 1)) };
			++m_pos;
			++m_col;
			return token;
		}

		[[nodiscard]] constexpr Token LexNumber() noexcept
		{
			const std::size_t startPosition{ m_pos };
			const std::uint32_t startColumn{ m_col };

			if (m_src[m_pos] == '-')
			{
				++m_pos;
				++m_col;
			}

			while (m_pos < m_src.size() && m_src[m_pos] >= '0' && m_src[m_pos] <= '9')
			{
				++m_pos;
				++m_col;
			}

			return Token{ .kind = TokenKind::Immediate,
				          .text = m_src.substr(startPosition, m_pos - startPosition),
				          .line = m_line,
				          .col = startColumn };
		}

		[[nodiscard]] constexpr Token LexWord() noexcept
		{
			const std::size_t startPosition{ m_pos };
			const std::uint32_t startColumn{ m_col };

			while (m_pos < m_src.size() && (IsAlNum(m_src[m_pos]) || m_src[m_pos] == '_'))
			{
				++m_pos;
				++m_col;
			}

			const std::string_view word{ m_src.substr(startPosition, m_pos - startPosition) };

			// Peek: if next non-space char is ':', this is a label.
			std::size_t peek = m_pos;
			while (peek < m_src.size() && (m_src[peek] == ' ' || m_src[peek] == '\t')) { ++peek; }

			if (peek < m_src.size() && m_src[peek] == ':')
			{
				m_pos = peek + 1;
				m_col = startColumn + static_cast<std::uint32_t>(m_pos - startPosition);
				return Token{ .kind = TokenKind::Label, .text = word, .line = m_line, .col = startColumn };
			}

			if (IsRegister(word))
			{
				return Token{ .kind = TokenKind::Register, .text = word, .line = m_line, .col = startColumn };
			}
			if (IsMnemonic(word))
			{
				return Token{ .kind = TokenKind::Mnemonic, .text = word, .line = m_line, .col = startColumn };
			}

			return Token{ .kind = TokenKind::Unknown, .text = word, .line = m_line, .col = startColumn };
		}

		std::string_view m_src;
		std::size_t m_pos{ 0 };
		std::uint32_t m_line{ 1 };
		std::uint32_t m_col{ 1 };
	};
} // namespace asmstudio::text
