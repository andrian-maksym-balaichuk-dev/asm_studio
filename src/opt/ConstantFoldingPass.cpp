#include <asmstudio/opt/Optimizer.h>
#include <asmstudio/support/Overloaded.h>

#include <algorithm>
#include <optional>

namespace asmstudio
{
	namespace
	{

		[[nodiscard]] bool IsFoldableOp(ir::Op opcode) noexcept
		{
			switch (opcode)
			{
			case ir::Op::Add:
			case ir::Op::Sub:
			case ir::Op::Mul:
			case ir::Op::Div:
			case ir::Op::Mod:
			case ir::Op::And:
			case ir::Op::Or:
			case ir::Op::Xor:
			case ir::Op::Neg:
			case ir::Op::Not:
			case ir::Op::Cmp: return true;
			case ir::Op::Const:
			case ir::Op::Copy:
			case ir::Op::Shl:
			case ir::Op::Shr:
			case ir::Op::Jmp:
			case ir::Op::BrTrue:
			case ir::Op::Call:
			case ir::Op::Ret:
			case ir::Op::Load:
			case ir::Op::Store:
			default: return false;
			}
		}

		[[nodiscard]] bool AllInputsAreConstant(const ir::Instr& instruction, const ir::Function& function) noexcept
		{
			if (instruction.inputs.empty())
			{
				return false;
			}
			return std::ranges::all_of(instruction.inputs, [&function](const ValueId inputId) {
				return (inputId.value < function.values.size()) && function.values[inputId.value].constant.has_value();
			});
		}

		[[nodiscard]] std::optional<ir::Constant> FoldCmp(CmpKind kind, int64_t leftValue, int64_t rightValue) noexcept
		{
			switch (kind)
			{
			case CmpKind::Lt: return bool{ leftValue < rightValue };
			case CmpKind::Le: return bool{ leftValue <= rightValue };
			case CmpKind::Eq: return bool{ leftValue == rightValue };
			case CmpKind::Ne: return bool{ leftValue != rightValue };
			case CmpKind::Ge: return bool{ leftValue >= rightValue };
			case CmpKind::Gt: return bool{ leftValue > rightValue };
			}
			return std::nullopt;
		}

		[[nodiscard]] std::optional<ir::Constant>
		FoldBinaryInt(ir::Op opcode, int64_t leftValue, int64_t rightValue, std::optional<CmpKind> cmpKind) noexcept
		{
			switch (opcode)
			{
			case ir::Op::Add:
				return static_cast<int64_t>(static_cast<uint64_t>(leftValue) + static_cast<uint64_t>(rightValue));
			case ir::Op::Sub:
				return static_cast<int64_t>(static_cast<uint64_t>(leftValue) - static_cast<uint64_t>(rightValue));
			case ir::Op::Mul:
				return static_cast<int64_t>(static_cast<uint64_t>(leftValue) * static_cast<uint64_t>(rightValue));
			case ir::Op::Div:
				return ((rightValue != 0) && (rightValue != -1)) ? std::optional<ir::Constant>{ leftValue / rightValue } :
				                                                   std::nullopt;
			case ir::Op::Mod:
				return ((rightValue != 0) && (rightValue != -1)) ? std::optional<ir::Constant>{ leftValue % rightValue } :
				                                                   std::nullopt;
			case ir::Op::And: return leftValue & rightValue;
			case ir::Op::Or: return leftValue | rightValue;
			case ir::Op::Xor: return leftValue ^ rightValue;
			case ir::Op::Cmp: return cmpKind ? FoldCmp(*cmpKind, leftValue, rightValue) : std::nullopt;
			case ir::Op::Const:
			case ir::Op::Copy:
			case ir::Op::Shl:
			case ir::Op::Shr:
			case ir::Op::Neg:
			case ir::Op::Not:
			case ir::Op::Jmp:
			case ir::Op::BrTrue:
			case ir::Op::Call:
			case ir::Op::Ret:
			case ir::Op::Load:
			case ir::Op::Store:
			default: return std::nullopt;
			}
		}

		[[nodiscard]] std::optional<ir::Constant> FoldUnary(ir::Op opcode, const ir::Constant& operand) noexcept
		{
			switch (opcode)
			{
			case ir::Op::Neg:
				return std::visit(
				    Overloaded{
				        [](int64_t v) noexcept -> ir::Constant {
					        return static_cast<int64_t>(0U - static_cast<uint64_t>(v));
				        },
				        [](uint64_t v) noexcept -> ir::Constant { return 0U - v; },
				        [](double v) noexcept -> ir::Constant { return -v; },
				        [](bool v) noexcept -> ir::Constant { return !v; },
				    },
				    operand);
			case ir::Op::Not:
				return std::visit(
				    Overloaded{
				        [](int64_t v) noexcept -> ir::Constant { return ~v; },
				        [](uint64_t v) noexcept -> ir::Constant { return ~v; },
				        [](double) noexcept -> ir::Constant { return double{ 0 }; },
				        [](bool v) noexcept -> ir::Constant { return !v; },
				    },
				    operand);
			case ir::Op::Const:
			case ir::Op::Copy:
			case ir::Op::Add:
			case ir::Op::Sub:
			case ir::Op::Mul:
			case ir::Op::Div:
			case ir::Op::Mod:
			case ir::Op::And:
			case ir::Op::Or:
			case ir::Op::Xor:
			case ir::Op::Shl:
			case ir::Op::Shr:
			case ir::Op::Cmp:
			case ir::Op::Jmp:
			case ir::Op::BrTrue:
			case ir::Op::Call:
			case ir::Op::Ret:
			case ir::Op::Load:
			case ir::Op::Store:
			default: return std::nullopt;
			}
		}
	} // namespace

	[[nodiscard]] bool ConstantFolding::Run(ir::Function& function)
	{
		static constexpr std::size_t KBinaryInputCount{ 2 };

		bool changed{ false };

		for (auto& block : function.blocks)
		{
			for (auto& instruction : block.instrs)
			{
				if (!AllInputsAreConstant(instruction, function) || !instruction.output)
				{
					continue;
				}
				if (!IsFoldableOp(instruction.op))
				{
					continue;
				}

				if (instruction.inputs.size() == KBinaryInputCount)
				{
					const ir::Constant& leftConstant{ function.values[instruction.inputs[0].value].constant.value_or(ir::Constant{}) };
					const ir::Constant& rightConstant{ function.values[instruction.inputs[1].value].constant.value_or(ir::Constant{}) };

					if (std::holds_alternative<int64_t>(leftConstant) && std::holds_alternative<int64_t>(rightConstant))
					{
						const int64_t leftValue{ std::get<int64_t>(leftConstant) };
						const int64_t rightValue{ std::get<int64_t>(rightConstant) };
						const auto foldedConstant{ FoldBinaryInt(instruction.op, leftValue, rightValue, instruction.cmpKind) };

						if (foldedConstant)
						{
							function.values[instruction.output->value].constant = foldedConstant;
							instruction.op = ir::Op::Const;
							instruction.constVal = foldedConstant;
							instruction.cmpKind = std::nullopt;
							instruction.inputs.clear();
							changed = true;
						}
					}
				}
				else if (instruction.inputs.size() == 1)
				{
					const ir::Constant& operand{ function.values[instruction.inputs[0].value].constant.value_or(ir::Constant{}) };
					const auto foldedConstant{ FoldUnary(instruction.op, operand) };

					if (foldedConstant)
					{
						function.values[instruction.output->value].constant = foldedConstant;
						instruction.op = ir::Op::Const;
						instruction.constVal = foldedConstant;
						instruction.inputs.clear();
						changed = true;
					}
				}
			}
		}
		return changed;
	}
} // namespace asmstudio
