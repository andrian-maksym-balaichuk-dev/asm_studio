#pragma once

#include <asmstudio/text/AsmProgram.h>
#include <asmstudio/text/Lexer.h>
#include <asmstudio/text/Token.h>

#include <string_view>

namespace asmstudio::text
{
	/**
	 * @brief Parses assembly text into any container with the Add functions and InstructionCount() of ParsedProgram.
	 *
	 * @tparam Program Container to fill; it decides how much fits.
	 * @param src Text the result views into.
	 * @return The parsed program.
	 */
	template <typename Program>
	[[nodiscard]] constexpr Program ParseInto(std::string_view src)
	{
		Program parsedProgram{};
		Lexer lexer{ src };

		auto skipIgnorableTokens = [&](Token& token) {
			while (token.kind == TokenKind::Newline || token.kind == TokenKind::Comment) { token = lexer.Next(); }
		};

		Token token{ lexer.Next() };
		skipIgnorableTokens(token);

		while (token.kind != TokenKind::Eof)
		{
			if (token.kind == TokenKind::Label)
			{
				parsedProgram.AddLabel(token.text, static_cast<std::uint32_t>(parsedProgram.InstructionCount()), token.line);
				token = lexer.Next();
				skipIgnorableTokens(token);
				continue;
			}

			if (token.kind == TokenKind::Mnemonic)
			{
				const std::string_view mnemonic{ token.text };
				const std::uint32_t instructionLine{ token.line };
				std::string_view firstOperand{};
				std::string_view secondOperand{};

				token = lexer.Next();

				if (token.kind == TokenKind::Register || token.kind == TokenKind::Immediate || token.kind == TokenKind::Unknown)
				{
					firstOperand = token.text;
					token = lexer.Next();

					if (token.kind == TokenKind::Comma)
					{
						token = lexer.Next();
						if (token.kind == TokenKind::Register || token.kind == TokenKind::Immediate ||
						    token.kind == TokenKind::Label || token.kind == TokenKind::Unknown)
						{
							secondOperand = token.text;
							token = lexer.Next();
						}
						else
						{
							parsedProgram.AddDiagnostic("expected operand after ','", token.line, token.col, true);
						}
					}
				}

				if (token.kind == TokenKind::Comment)
				{
					token = lexer.Next();
				}

				if (token.kind != TokenKind::Newline && token.kind != TokenKind::Eof)
				{
					parsedProgram.AddDiagnostic("expected newline after instruction", token.line, token.col, false);

					while (token.kind != TokenKind::Newline && token.kind != TokenKind::Eof) { token = lexer.Next(); }
				}

				parsedProgram.AddInstruction(mnemonic, firstOperand, secondOperand, instructionLine);
				skipIgnorableTokens(token);
				continue;
			}

			if (token.kind == TokenKind::Comment || token.kind == TokenKind::Newline)
			{
				skipIgnorableTokens(token);
				continue;
			}

			parsedProgram.AddDiagnostic("unexpected token", token.line, token.col, false);
			token = lexer.Next();
		}

		return parsedProgram;
	}

	/**
	 * @brief Parses assembly text, collecting complaints instead of stopping.
	 *
	 * @param src Text the result views into.
	 * @return The parsed program.
	 */
	[[nodiscard]] constexpr ParsedProgram Parse(std::string_view src) noexcept
	{
		return ParseInto<ParsedProgram>(src);
	}
} // namespace asmstudio::text
