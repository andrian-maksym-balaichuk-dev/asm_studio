#include <asmstudio/lang/Compiler.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <format>
#include <map>
#include <utility>

namespace asmstudio::lang
{
	namespace
	{
		// Deeper nesting would recurse the compiler itself off its stack.
		constexpr std::size_t MaxNesting{ 64 };
		// Stands for the frame size, which is only known once the whole function is read.
		constexpr std::string_view FramePlaceholder{ "????????" };

		struct Token
		{
			std::string_view text; /**< empty at the end of the source */
			std::uint32_t line{};
			std::uint32_t col{};
		};

		[[nodiscard]] bool IsDigit(const char character) noexcept
		{
			return (character >= '0') && (character <= '9');
		}

		[[nodiscard]] bool IsWordCharacter(const char character) noexcept
		{
			return (character == '_') || ((character >= 'a') && (character <= 'z')) ||
			    ((character >= 'A') && (character <= 'Z')) || IsDigit(character);
		}

		[[nodiscard]] std::vector<Token> Tokenize(const std::string_view source)
		{
			std::vector<Token> tokens{};
			std::uint32_t line{ 1 };
			std::size_t lineStart{ 0 };
			std::size_t at{ 0 };
			while (at < source.size())
			{
				const char character{ source[at] };
				if (character == '\n')
				{
					++line;
					lineStart = ++at;
					continue;
				}
				if ((character == ' ') || (character == '\t') || (character == '\r'))
				{
					++at;
					continue;
				}
				if (source.substr(at).starts_with("//"))
				{
					while ((at < source.size()) && (source[at] != '\n')) { ++at; }
					continue;
				}

				std::size_t length{ 1 };
				if (IsWordCharacter(character))
				{
					while (((at + length) < source.size()) && IsWordCharacter(source[at + length])) { ++length; }
				}
				else
				{
					const std::string_view pair{ source.substr(at, 2) };
					if ((pair == "==") || (pair == "!=") || (pair == "<=") || (pair == ">="))
					{
						length = 2;
					}
				}
				tokens.push_back({ source.substr(at, length), line, static_cast<std::uint32_t>(at - lineStart + 1) });
				at += length;
			}
			tokens.push_back({ {}, line, static_cast<std::uint32_t>(at - lineStart + 1) });
			return tokens;
		}

		[[nodiscard]] bool IsNumber(const std::string_view text) noexcept
		{
			return !text.empty() && IsDigit(text.front());
		}

		[[nodiscard]] bool IsName(const std::string_view text) noexcept
		{
			constexpr std::array<std::string_view, 7> Keywords{ "fn", "let", "if", "else", "while", "return", "mem" };
			return !text.empty() && IsWordCharacter(text.front()) && !IsNumber(text) &&
			    (std::ranges::find(Keywords, text) == Keywords.end());
		}

		/**
		 * Recursive descent that writes assembly as it reads. An expression leaves its value in r0; r15 is the
		 * frame of the running function, and r1 and r2 hold the other operand and an address.
		 * Only the first error is kept, and every loop stops once there is one.
		 */
		class Compiler
		{
		public:
			explicit Compiler(const std::string_view source) : m_tokens{ Tokenize(source) } {}

			[[nodiscard]] std::expected<Compiled, DiagnosticBag> Run()
			{
				Emit(std::format("mov r15, {}", FrameBase), 0);
				Emit("call fn_main", 0);
				Emit("ret", 0);
				while (!Failed() && !Peek().text.empty()) { Function(); }

				if (!Failed() && !m_parameters.contains("main"))
				{
					Error(Peek(), "there is no fn main()");
				}
				for (const auto& [callee, arguments] : m_calls)
				{
					const auto found{ m_parameters.find(callee.text) };
					if (found == m_parameters.end())
					{
						Error(callee, std::format("unknown function '{}'", callee.text));
					}
					else if (found->second != arguments)
					{
						Error(callee, std::format("'{}' takes {} argument(s), not {}", callee.text, found->second, arguments));
					}
				}

				if (Failed())
				{
					return std::unexpected(std::move(m_diagnostics));
				}
				return std::move(m_output);
			}

		private:
			[[nodiscard]] bool Failed() const noexcept
			{
				return m_diagnostics.HasErrors();
			}

			void Error(const Token& token, std::string message)
			{
				if (!Failed())
				{
					m_diagnostics.Emit(
					    Severity::Error, std::move(message), SourceRange{ .line = token.line, .col = token.col });
				}
			}

			[[nodiscard]] const Token& Peek(const std::size_t ahead = 0) const noexcept
			{
				return m_tokens[std::min(m_next + ahead, m_tokens.size() - 1)];
			}

			const Token& Take() noexcept
			{
				const Token& token{ Peek() };
				m_next = std::min(m_next + 1, m_tokens.size() - 1);
				return token;
			}

			[[nodiscard]] bool Accept(const std::string_view text) noexcept
			{
				if (Peek().text != text)
				{
					return false;
				}
				Take();
				return true;
			}

			void Expect(const std::string_view text)
			{
				if (!Accept(text))
				{
					const std::string_view found{ Peek().text.empty() ? "the end" : Peek().text };
					Error(Peek(), std::format("expected '{}' before {}", text, found));
				}
			}

			const Token& Name()
			{
				const Token& token{ Take() };
				if (!IsName(token.text))
				{
					Error(token, std::format("expected a name, got '{}'", token.text));
				}
				return token;
			}

			void Emit(const std::string_view instruction, const std::uint32_t line)
			{
				m_output.assembly += instruction;
				m_output.assembly += '\n';
				m_output.lines.push_back(line);
			}

			void Emit(const std::string_view instruction)
			{
				Emit(instruction, m_line);
			}

			[[nodiscard]] std::string NewLabel()
			{
				return std::format("L{}", m_labels++);
			}

			[[nodiscard]] bool Enter()
			{
				if (++m_nesting > MaxNesting)
				{
					Error(Peek(), "nested too deeply");
				}
				return !Failed();
			}

			void Leave() noexcept
			{
				--m_nesting;
			}

			void Declare(const Token& name)
			{
				if (!m_locals.emplace(name.text, m_locals.size()).second)
				{
					Error(name, std::format("'{}' is already declared", name.text));
				}
			}

			// Leaves the address of a variable in r2.
			void Address(const Token& name)
			{
				const auto found{ m_locals.find(name.text) };
				if (found == m_locals.end())
				{
					Error(name, std::format("unknown variable '{}'", name.text));
					return;
				}
				Emit("mov r2, r15");
				Emit(std::format("add r2, {}", found->second));
			}

			void Function()
			{
				Expect("fn");
				const Token& name{ Name() };
				m_line = name.line;
				m_locals.clear();
				m_frameUses.clear();
				Emit(std::format("fn_{}:", name.text));

				std::vector<Token> parameters{};
				Expect("(");
				while (!Failed() && !Accept(")"))
				{
					parameters.push_back(Name());
					Declare(parameters.back());
					if (Peek().text != ")")
					{
						Expect(",");
					}
				}
				if (!m_parameters.emplace(name.text, parameters.size()).second)
				{
					Error(name, std::format("fn {} is defined twice", name.text));
				}
				// The caller pushed the arguments in order, so the last one comes off first.
				for (auto parameter{ parameters.rbegin() }; parameter != parameters.rend(); ++parameter)
				{
					Address(*parameter);
					Emit("pop r0");
					Emit("store r2, r0");
				}

				Block();
				Emit("mov r0, 0");
				Emit("ret");

				// A call moves r15 past this frame.
				for (const std::size_t position : m_frameUses)
				{
					m_output.assembly.replace(position, FramePlaceholder.size(), std::format("{:<8}", m_locals.size()));
				}
			}

			void Block()
			{
				Expect("{");
				if (Enter())
				{
					while (!Failed() && !Accept("}")) { Statement(); }
				}
				Leave();
			}

			void Statement()
			{
				const Token& first{ Peek() };
				m_line = first.line;
				if (first.text.empty())
				{
					Error(first, "expected '}' before the end");
				}
				else if (Accept("let"))
				{
					const Token& name{ Name() };
					Expect("=");
					Expression();
					Declare(name);
					Store(name);
				}
				else if (Accept("return"))
				{
					Expression();
					Expect(";");
					Emit("ret r0");
				}
				else if (Accept("mem"))
				{
					Expect("[");
					Expression();
					Emit("push r0");
					Expect("]");
					Expect("=");
					Expression();
					Expect(";");
					Emit("pop r2");
					Emit("store r2, r0");
				}
				else if (Accept("if"))
				{
					If();
				}
				else if (Accept("while"))
				{
					While();
				}
				else if (Peek(1).text == "(")
				{
					Call(Name());
					Expect(";");
				}
				else
				{
					const Token& name{ Name() };
					Expect("=");
					Expression();
					Store(name);
				}
			}

			void Store(const Token& name)
			{
				Expect(";");
				Address(name);
				Emit("store r2, r0");
			}

			// Jumps to the label when the condition is false.
			void Unless(const std::string& label)
			{
				constexpr std::array<std::pair<std::string_view, std::string_view>, 6> Opposite{ {
					{ "==", "jne" },
					{ "!=", "je" },
					{ "<", "jge" },
					{ "<=", "jg" },
					{ ">", "jle" },
					{ ">=", "jl" },
				} };
				Expect("(");
				Expression();
				std::string_view jump{};
				for (const auto& [comparison, opposite] : Opposite)
				{
					if (comparison == Peek().text)
					{
						jump = opposite;
					}
				}
				if (jump.empty())
				{
					Emit("cmp r0, 0");
					Emit(std::format("je {}", label));
				}
				else
				{
					Take();
					Emit("push r0");
					Expression();
					Emit("mov r1, r0");
					Emit("pop r0");
					Emit("cmp r0, r1");
					Emit(std::format("{} {}", jump, label));
				}
				Expect(")");
			}

			void If()
			{
				const std::string otherwise{ NewLabel() };
				const std::string end{ NewLabel() };
				Unless(otherwise);
				Block();
				Emit(std::format("jmp {}", end));
				Emit(std::format("{}:", otherwise));
				if (Accept("else"))
				{
					m_line = Peek().line;
					if (!Accept("if"))
					{
						Block();
					}
					else
					{
						if (Enter())
						{
							If();
						}
						Leave();
					}
				}
				Emit(std::format("{}:", end));
			}

			void While()
			{
				const std::string top{ NewLabel() };
				const std::string end{ NewLabel() };
				const std::uint32_t line{ m_line };
				Emit(std::format("{}:", top));
				Unless(end);
				Block();
				m_line = line;
				Emit(std::format("jmp {}", top));
				Emit(std::format("{}:", end));
			}

			void Call(const Token& name)
			{
				std::size_t arguments{ 0 };
				Expect("(");
				while (!Failed() && !Accept(")"))
				{
					Expression();
					Emit("push r0");
					++arguments;
					if (Peek().text != ")")
					{
						Expect(",");
					}
				}
				m_calls.emplace_back(name, arguments);
				MoveFrame("add");
				Emit(std::format("call fn_{}", name.text));
				MoveFrame("sub");
			}

			void MoveFrame(const std::string_view operation)
			{
				const std::string instruction{ std::format("{} r15, ", operation) };
				m_frameUses.push_back(m_output.assembly.size() + instruction.size());
				Emit(instruction + std::string{ FramePlaceholder });
			}

			void Expression()
			{
				if (Enter())
				{
					Term();
					while (!Failed() && ((Peek().text == "+") || (Peek().text == "-")))
					{
						const std::string_view operation{ (Take().text == "+") ? "add" : "sub" };
						Emit("push r0");
						Term();
						Emit("mov r1, r0");
						Emit("pop r0");
						Emit(std::format("{} r0, r1", operation));
					}
				}
				Leave();
			}

			void Term()
			{
				Unary();
				while (!Failed() && ((Peek().text == "*") || (Peek().text == "/") || (Peek().text == "%")))
				{
					const std::string_view operation{ Take().text };
					Emit("push r0");
					Unary();
					Emit("mov r1, r0");
					Emit("pop r0");
					if (operation == "%")
					{
						// There is no remainder instruction: a - (a / b) * b.
						Emit("mov r2, r0");
						Emit("div r2, r1");
						Emit("mul r2, r1");
						Emit("sub r0, r2");
					}
					else
					{
						Emit(std::format("{} r0, r1", (operation == "*") ? "mul" : "div"));
					}
				}
			}

			void Unary()
			{
				bool negate{ false };
				while (Accept("-")) { negate = !negate; }
				Primary();
				if (negate)
				{
					Emit("mov r1, r0");
					Emit("mov r0, 0");
					Emit("sub r0, r1");
				}
			}

			void Primary()
			{
				const Token& token{ Peek() };
				if (IsNumber(token.text))
				{
					std::int64_t value{};
					const auto* const end{ token.text.data() + token.text.size() };
					// NOLINTNEXTLINE(bugprone-suspicious-stringview-data-usage): from_chars takes the end pointer.
					const auto [last, error]{ std::from_chars(token.text.data(), end, value) };
					if ((error != std::errc{}) || (last != end))
					{
						Error(token, std::format("'{}' is not a 64-bit integer", token.text));
					}
					Take();
					Emit(std::format("mov r0, {}", value));
				}
				else if (Accept("("))
				{
					Expression();
					Expect(")");
				}
				else if (Accept("mem"))
				{
					Expect("[");
					Expression();
					Expect("]");
					Emit("load r0, r0");
				}
				else if (Peek(1).text == "(")
				{
					Call(Name());
				}
				else
				{
					Address(Name());
					Emit("load r0, r2");
				}
			}

			std::vector<Token> m_tokens;
			std::size_t m_next{};
			Compiled m_output;
			DiagnosticBag m_diagnostics;
			std::map<std::string_view, std::size_t> m_locals;
			std::map<std::string_view, std::size_t> m_parameters; /**< count per function */
			std::vector<std::pair<Token, std::size_t>> m_calls;   /**< callee and argument count, checked at the end */
			std::vector<std::size_t> m_frameUses;
			std::size_t m_labels{};
			std::size_t m_nesting{};
			std::uint32_t m_line{};
		};
	} // namespace

	bool IsProgram(std::string_view source) noexcept
	{
		while (!source.empty())
		{
			const std::size_t start{ source.find_first_not_of(" \t\r\n") };
			if (start == std::string_view::npos)
			{
				return false;
			}
			source.remove_prefix(start);
			if (!source.starts_with("//"))
			{
				return source.starts_with("fn ");
			}
			source.remove_prefix(std::min(source.find('\n'), source.size()));
		}
		return false;
	}

	std::expected<Compiled, DiagnosticBag> Compile(const std::string_view source)
	{
		return Compiler{ source }.Run();
	}
} // namespace asmstudio::lang
