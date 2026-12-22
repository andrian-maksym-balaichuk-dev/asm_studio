#include <asmstudio/text/Lowering.h>

#include <asmstudio/text/Parser.h>

#include <array>
#include <charconv>
#include <format>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace asmstudio::text
{
	namespace
	{
		constexpr std::size_t RegisterCount{ 16 };
		// Compiled programs are far longer than the fixed arrays of ParsedProgram hold.
		constexpr std::size_t MaxLoweredInstructions{ 2'048 };
		constexpr std::size_t MaxLoweredLabels{ 256 };

		struct LargeProgram
		{
			std::vector<ParsedInstruction> instructions;
			std::vector<ParsedLabel> labels;
			std::vector<ParseDiagnostic> diagnostics;

			[[nodiscard]] std::size_t InstructionCount() const noexcept
			{
				return instructions.size();
			}
			[[nodiscard]] std::size_t LabelCount() const noexcept
			{
				return labels.size();
			}
			[[nodiscard]] std::size_t DiagCount() const noexcept
			{
				return diagnostics.size();
			}

			void AddInstruction(const std::string_view mnemonic, const std::string_view firstOperand, const std::string_view secondOperand, const std::uint32_t line)
			{
				if (instructions.size() == MaxLoweredInstructions)
				{
					AddDiagnostic("too many instructions (limit 2048)", line, 0U, true);
					return;
				}
				instructions.push_back(
				    { .mnemonic = mnemonic, .firstOperand = firstOperand, .secondOperand = secondOperand, .line = line });
			}

			void AddLabel(const std::string_view name, const std::uint32_t instructionIndex, const std::uint32_t line)
			{
				if (labels.size() == MaxLoweredLabels)
				{
					AddDiagnostic("too many labels (limit 256)", line, 0U, true);
					return;
				}
				labels.push_back({ .name = name, .instructionIndex = instructionIndex, .line = line });
			}

			void AddDiagnostic(const std::string_view message, const std::uint32_t line, const std::uint32_t col, const bool isError)
			{
				if (diagnostics.size() < MaxDiagnostics)
				{
					diagnostics.push_back({ .message = message, .line = line, .col = col, .isError = isError });
				}
			}
		};

		[[nodiscard]] std::optional<CmpKind> JumpCondition(const std::string_view mnemonic) noexcept
		{
			constexpr std::array<std::pair<std::string_view, CmpKind>, 6> Jumps{ {
				{ "je", CmpKind::Eq },
				{ "jne", CmpKind::Ne },
				{ "jl", CmpKind::Lt },
				{ "jle", CmpKind::Le },
				{ "jg", CmpKind::Gt },
				{ "jge", CmpKind::Ge },
			} };
			for (const auto& [name, kind] : Jumps)
			{
				if (name == mnemonic)
				{
					return kind;
				}
			}
			return std::nullopt;
		}

		[[nodiscard]] std::optional<ir::Op> ArithmeticOp(const std::string_view mnemonic) noexcept
		{
			if (mnemonic == "add")
			{
				return ir::Op::Add;
			}
			if (mnemonic == "sub")
			{
				return ir::Op::Sub;
			}
			if (mnemonic == "mul")
			{
				return ir::Op::Mul;
			}
			if (mnemonic == "div")
			{
				return ir::Op::Div;
			}
			return std::nullopt;
		}

		class Lowerer
		{
		public:
			explicit Lowerer(const LargeProgram& program) : m_program{ program } {}

			[[nodiscard]] std::expected<ir::Module, DiagnosticBag> Run()
			{
				// The entry block only initialises, so a jump back to the first line does not reset registers.
				const std::size_t entry{ AddBlock("entry") };
				for (std::size_t number{ 0 }; number < RegisterCount; ++number)
				{
					m_registers[number] = NewValue();
					m_function.values[m_registers[number].value].name = std::format("r{}", number);
				}
				m_compareLeft = NewValue();
				m_compareRight = NewValue();
				for (std::size_t i{ 0 }; i < m_program.InstructionCount(); ++i)
				{
					m_hasCalls = m_hasCalls || (m_program.instructions[i].mnemonic == "call");
				}

				CreateLabelBlocks();
				InitialiseUsedSlots(entry);

				m_current = entry;
				bool terminated{ false };
				for (std::size_t index{ 0 }; index < m_program.InstructionCount(); ++index)
				{
					static_cast<void>(EnterBlockAt(index, terminated));
					m_line = m_program.instructions[index].line;
					terminated = LowerInstruction(m_program.instructions[index]);
					m_line = 0;
				}
				// A label after the last instruction, or a fall off the end, returns r0.
				terminated = EnterBlockAt(m_program.InstructionCount(), terminated);
				if (!terminated)
				{
					Return(m_registers[0]);
				}

				if (m_diagnostics.HasErrors())
				{
					return std::unexpected(std::move(m_diagnostics));
				}
				m_function.RebuildBlockIndex();
				ir::Module module{};
				module.name = "asm";
				module.functions.push_back(std::move(m_function));
				return module;
			}

		private:
			// Zeroes only what the program touches, which keeps listings and graphs short.
			void InitialiseUsedSlots(const std::size_t entry)
			{
				std::array<bool, RegisterCount> used{ true }; // r0 is the default result
				bool compares{ false };
				for (std::size_t i{ 0 }; i < m_program.InstructionCount(); ++i)
				{
					const ParsedInstruction& instruction{ m_program.instructions[i] };
					compares = compares || (instruction.mnemonic == "cmp") || JumpCondition(instruction.mnemonic);
					for (const std::string_view operand : { instruction.firstOperand, instruction.secondOperand })
					{
						if (const auto number{ RegisterNumber(operand) })
						{
							used[*number] = true;
						}
					}
				}
				for (std::size_t number{ 0 }; number < RegisterCount; ++number)
				{
					if (used[number])
					{
						Copy(Constant(0, entry), m_registers[number], entry);
					}
				}
				if (compares)
				{
					const ValueId zero{ Constant(0, entry) };
					Copy(zero, m_compareLeft, entry);
					Copy(zero, m_compareRight, entry);
				}
			}

			void Error(const std::uint32_t line, std::string message)
			{
				m_diagnostics.Emit(Severity::Error, std::move(message), SourceRange{ .line = line, .col = 1 });
			}

			std::size_t AddBlock(std::string name)
			{
				const auto index{ m_function.blocks.size() };
				m_function.blocks.push_back({ std::move(name), BlockId{ static_cast<std::uint32_t>(index) }, {} });
				return index;
			}

			void CreateLabelBlocks()
			{
				for (std::size_t i{ 0 }; i < m_program.LabelCount(); ++i)
				{
					const ParsedLabel& label{ m_program.labels[i] };
					if (m_labels.contains(label.name))
					{
						Error(label.line, std::format("label '{}' is defined twice", label.name));
						continue;
					}
					// Labels on the same instruction share one block.
					const auto found{ m_blockAt.find(label.instructionIndex) };
					const std::size_t block{ (found != m_blockAt.end()) ? found->second : AddBlock(std::string{ label.name }) };
					m_blockAt.emplace(label.instructionIndex, block);
					m_labels.emplace(label.name, block);
				}
			}

			// Switches to the block of the label at this instruction, if there is one.
			bool EnterBlockAt(const std::size_t index, const bool terminated)
			{
				const auto found{ m_blockAt.find(static_cast<std::uint32_t>(index)) };
				if (found != m_blockAt.end())
				{
					if (!terminated)
					{
						Jump(found->second);
					}
					m_current = found->second;
					return false;
				}
				if (terminated && (index < m_program.InstructionCount()))
				{
					m_current = AddBlock(std::format("after_{}", index));
					return false;
				}
				return terminated;
			}

			[[nodiscard]] ValueId NewValue(const std::optional<ir::Constant> constant = std::nullopt)
			{
				const ValueId id{ static_cast<std::uint32_t>(m_function.values.size()) };
				m_function.values.push_back({ DataType::Int64, constant });
				return id;
			}

			void Emit(ir::Instr instruction, const std::size_t block)
			{
				instruction.line = m_line;
				m_function.blocks[block].instrs.push_back(std::move(instruction));
			}

			[[nodiscard]] ValueId Constant(const std::int64_t value, const std::size_t block)
			{
				const ValueId id{ NewValue(ir::Constant{ value }) };
				ir::Instr instruction{};
				instruction.op = ir::Op::Const;
				instruction.output = id;
				instruction.constVal = ir::Constant{ value };
				Emit(std::move(instruction), block);
				return id;
			}

			void Copy(const ValueId from, const ValueId to, const std::size_t block)
			{
				ir::Instr instruction{};
				instruction.op = ir::Op::Copy;
				instruction.inputs = { from };
				instruction.output = to;
				Emit(std::move(instruction), block);
			}

			void Jump(const std::size_t target)
			{
				ir::Instr instruction{};
				instruction.op = ir::Op::Jmp;
				instruction.trueTarget = m_function.blocks[target].id;
				Emit(std::move(instruction), m_current);
			}

			void Return(const ValueId value)
			{
				ir::Instr instruction{};
				instruction.op = ir::Op::Ret;
				instruction.inputs = { value };
				Emit(std::move(instruction), m_current);
			}

			[[nodiscard]] static std::optional<std::size_t> RegisterNumber(const std::string_view operand) noexcept
			{
				if (!IsRegister(operand))
				{
					return std::nullopt;
				}
				std::size_t number{};
				std::from_chars(operand.data() + 1, operand.data() + operand.size(), number);
				return number;
			}

			[[nodiscard]] std::optional<ValueId> Register(const std::string_view operand) const noexcept
			{
				const auto number{ RegisterNumber(operand) };
				return number ? std::optional{ m_registers[*number] } : std::nullopt;
			}

			// A register or an integer literal.
			[[nodiscard]] std::optional<ValueId> Source(const ParsedInstruction& instruction, const std::string_view operand)
			{
				if (const auto slot{ Register(operand) })
				{
					return slot;
				}
				std::int64_t value{};
				const auto* const end{ operand.data() + operand.size() };
				// NOLINTNEXTLINE(bugprone-suspicious-stringview-data-usage): from_chars takes the end pointer.
				const auto [last, error]{ std::from_chars(operand.data(), end, value) };
				if ((error == std::errc{}) && (last == end) && !operand.empty())
				{
					return Constant(value, m_current);
				}
				Error(
				    instruction.line,
				    std::format("'{}': expected a register r0-r15 or a 64-bit integer, got '{}'", instruction.mnemonic, operand));
				return std::nullopt;
			}

			[[nodiscard]] std::optional<std::size_t> Target(const ParsedInstruction& instruction)
			{
				const auto found{ m_labels.find(instruction.firstOperand) };
				if (found == m_labels.end() || !instruction.secondOperand.empty())
				{
					Error(instruction.line, std::format("'{}': unknown label '{}'", instruction.mnemonic, instruction.firstOperand));
					return std::nullopt;
				}
				return found->second;
			}

			// Returns true when the instruction ends the block.
			bool LowerInstruction(const ParsedInstruction& instruction)
			{
				const std::string_view mnemonic{ instruction.mnemonic };
				if (mnemonic == "ret")
				{
					if (!instruction.secondOperand.empty())
					{
						Error(instruction.line, "'ret' takes at most one operand");
						return true;
					}
					const std::string_view operand{ instruction.firstOperand.empty() ? "r0" : instruction.firstOperand };
					if (const auto value{ Source(instruction, operand) })
					{
						// A caller reads the result from r0, so with calls every return goes through it.
						if (m_hasCalls && (*value != m_registers[0]))
						{
							Copy(*value, m_registers[0], m_current);
						}
						Return(m_hasCalls ? m_registers[0] : *value);
					}
					return true;
				}
				if (mnemonic == "jmp")
				{
					if (const auto target{ Target(instruction) })
					{
						Jump(*target);
					}
					return true;
				}
				if (const auto condition{ JumpCondition(mnemonic) })
				{
					ConditionalJump(instruction, *condition);
					return false;
				}

				if (mnemonic == "call")
				{
					Call(instruction);
					return false;
				}
				if ((mnemonic == "push") || (mnemonic == "pop") || (mnemonic == "load") || (mnemonic == "store"))
				{
					Memory(instruction);
					return false;
				}

				const auto operation{ ArithmeticOp(mnemonic) };
				if ((mnemonic != "mov") && (mnemonic != "cmp") && !operation)
				{
					Error(instruction.line, std::format("unknown instruction '{}'", mnemonic));
					return false;
				}

				const auto destination{ Register(instruction.firstOperand) };
				if (mnemonic == "cmp")
				{
					const auto left{ Source(instruction, instruction.firstOperand) };
					const auto right{ Source(instruction, instruction.secondOperand) };
					if (left && right)
					{
						Copy(*left, m_compareLeft, m_current);
						Copy(*right, m_compareRight, m_current);
					}
					return false;
				}
				if (!destination)
				{
					Error(instruction.line, std::format("'{}': the first operand must be a register", mnemonic));
					return false;
				}
				const auto source{ Source(instruction, instruction.secondOperand) };
				if (!source)
				{
					return false;
				}
				if (!operation)
				{
					Copy(*source, *destination, m_current);
					return false;
				}
				const ValueId result{ NewValue() };
				ir::Instr arithmetic{};
				arithmetic.op = *operation;
				arithmetic.inputs = { *destination, *source };
				arithmetic.output = result;
				Emit(std::move(arithmetic), m_current);
				Copy(result, *destination, m_current);
				return false;
			}

			void Call(const ParsedInstruction& instruction)
			{
				const auto target{ Target(instruction) };
				if (!target)
				{
					return;
				}
				const std::size_t next{ AddBlock(std::format("return_{}", m_function.blocks.size())) };
				ir::Instr call{};
				call.op = ir::Op::Call;
				call.trueTarget = m_function.blocks[*target].id;
				call.falseTarget = m_function.blocks[next].id;
				Emit(std::move(call), m_current);
				m_current = next;
			}

			// push x | pop r | load r, address | store address, x
			void Memory(const ParsedInstruction& instruction)
			{
				const std::string_view mnemonic{ instruction.mnemonic };
				const bool single{ (mnemonic == "push") || (mnemonic == "pop") };
				if (instruction.firstOperand.empty() || (instruction.secondOperand.empty() != single))
				{
					Error(instruction.line, std::format("'{}' takes {}", mnemonic, single ? "one operand" : "two operands"));
					return;
				}

				ir::Instr access{};
				if ((mnemonic == "pop") || (mnemonic == "load"))
				{
					access.op = (mnemonic == "pop") ? ir::Op::Pop : ir::Op::Load;
					access.output = Register(instruction.firstOperand);
					if (!access.output)
					{
						Error(instruction.line, std::format("'{}': the first operand must be a register", mnemonic));
						return;
					}
				}
				else
				{
					access.op = (mnemonic == "push") ? ir::Op::Push : ir::Op::Store;
				}

				for (const std::string_view operand :
				     { (access.output ? std::string_view{} : instruction.firstOperand), instruction.secondOperand })
				{
					if (operand.empty())
					{
						continue;
					}
					const auto value{ Source(instruction, operand) };
					if (!value)
					{
						return;
					}
					access.inputs.push_back(*value);
				}
				Emit(std::move(access), m_current);
			}

			void ConditionalJump(const ParsedInstruction& instruction, const CmpKind condition)
			{
				const auto target{ Target(instruction) };
				if (!target)
				{
					return;
				}
				const ValueId flag{ NewValue() };
				m_function.values[flag.value].type = DataType::Bool;
				ir::Instr compare{};
				compare.op = ir::Op::Cmp;
				compare.inputs = { m_compareLeft, m_compareRight };
				compare.output = flag;
				compare.cmpKind = condition;
				Emit(std::move(compare), m_current);

				const std::size_t next{ AddBlock(std::format("else_{}", m_function.blocks.size())) };
				ir::Instr branch{};
				branch.op = ir::Op::BrTrue;
				branch.inputs = { flag };
				branch.trueTarget = m_function.blocks[*target].id;
				branch.falseTarget = m_function.blocks[next].id;
				Emit(std::move(branch), m_current);
				m_current = next;
			}

			const LargeProgram& m_program;
			ir::Function m_function{ .name = "main", .blocks = {}, .values = {}, .blockIndex = {} };
			DiagnosticBag m_diagnostics;
			std::map<std::string_view, std::size_t> m_labels;
			std::map<std::uint32_t, std::size_t> m_blockAt;
			std::array<ValueId, RegisterCount> m_registers{};
			ValueId m_compareLeft{};
			ValueId m_compareRight{};
			std::size_t m_current{};
			std::uint32_t m_line{};
			bool m_hasCalls{};
		};
	} // namespace

	std::expected<ir::Module, DiagnosticBag> Lower(const std::string_view source)
	{
		const auto program{ ParseInto<LargeProgram>(source) };
		if (program.DiagCount() > 0)
		{
			// Every parser complaint means part of the line was skipped, so none is only a warning.
			DiagnosticBag diagnostics{};
			for (std::size_t i{ 0 }; i < program.DiagCount(); ++i)
			{
				const ParseDiagnostic& found{ program.diagnostics[i] };
				diagnostics.Emit(
				    Severity::Error, std::string{ found.message }, SourceRange{ .line = found.line, .col = found.col });
			}
			return std::unexpected(std::move(diagnostics));
		}
		return Lowerer{ program }.Run();
	}
} // namespace asmstudio::text
