#include <asmstudio/opt/Optimizer.h>
#include <asmstudio/support/Overloaded.h>

#include <algorithm>
#include <optional>
#include <vector>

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
			case ir::Op::Push:
			case ir::Op::Pop:
			default: return false;
			}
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
			case ir::Op::Push:
			case ir::Op::Pop:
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
			case ir::Op::Push:
			case ir::Op::Pop:
			default: return std::nullopt;
			}
		}

		using Known = std::vector<std::optional<ir::Constant>>; /**< what each value holds, where that is certain */

		// The constant an instruction writes, if everything it reads is known.
		[[nodiscard]] std::optional<ir::Constant> Evaluate(const ir::Instr& instruction, const Known& known)
		{
			if (instruction.op == ir::Op::Const)
			{
				return instruction.constVal;
			}
			const bool copy{ instruction.op == ir::Op::Copy };
			if ((!copy && !IsFoldableOp(instruction.op)) || instruction.inputs.empty() ||
			    !std::ranges::all_of(instruction.inputs, [&known](const ValueId input) {
				    return (input.value < known.size()) && known[input.value].has_value();
			    }))
			{
				return std::nullopt;
			}

			const ir::Constant first{ known[instruction.inputs[0].value].value_or(ir::Constant{}) };
			if (copy)
			{
				return first;
			}
			if (instruction.inputs.size() == 1)
			{
				return FoldUnary(instruction.op, first);
			}
			const ir::Constant second{ known[instruction.inputs[1].value].value_or(ir::Constant{}) };
			if (!std::holds_alternative<int64_t>(first) || !std::holds_alternative<int64_t>(second))
			{
				return std::nullopt;
			}
			return FoldBinaryInt(instruction.op, std::get<int64_t>(first), std::get<int64_t>(second), instruction.cmpKind);
		}

		void Apply(const ir::Instr& instruction, Known& known)
		{
			if (instruction.output && (instruction.output->value < known.size()))
			{
				known[instruction.output->value] = Evaluate(instruction, known);
			}
		}

		[[nodiscard]] std::vector<std::size_t> CountWriters(const ir::Function& function)
		{
			std::vector<std::size_t> writers(function.values.size(), 0);
			for (const auto& block : function.blocks)
			{
				for (const auto& instruction : block.instrs)
				{
					if (instruction.output && (instruction.output->value < writers.size()))
					{
						++writers[instruction.output->value];
					}
				}
			}
			return writers;
		}

		// What is known on entry to each block, over every path that can reach it; empty for unreachable blocks.
		[[nodiscard]] std::vector<std::optional<Known>> Propagate(const ir::Function& function)
		{
			const auto writers{ CountWriters(function) };
			Known initial(function.values.size());
			for (std::size_t value{ 0 }; value < function.values.size(); ++value)
			{
				// The simulator reads the constant of a value nothing writes.
				if (writers[value] == 0)
				{
					initial[value] = function.values[value].constant;
				}
			}

			const Known afterCall{ initial };
			std::vector<std::optional<Known>> entry(function.blocks.size());
			entry.front() = std::move(initial);
			std::vector<std::size_t> worklist{ 0 };

			while (!worklist.empty())
			{
				const std::size_t current{ worklist.back() };
				worklist.pop_back();

				Known known{ entry[current].value_or(Known{}) };
				for (const auto& instruction : function.blocks[current].instrs)
				{
					Apply(instruction, known);

					std::optional<BlockId> first{ instruction.trueTarget };
					std::optional<BlockId> second{ instruction.falseTarget };
					if ((instruction.op == ir::Op::BrTrue) && !instruction.inputs.empty())
					{
						// A branch on a known condition has one way out.
						const auto& condition{ known[instruction.inputs[0].value] };
						if (condition && std::holds_alternative<bool>(*condition))
						{
							(std::get<bool>(*condition) ? second : first) = std::nullopt;
						}
					}

					for (const auto target : { first, second })
					{
						// A subroutine may have changed anything by the time it returns.
						const bool returning{ (instruction.op == ir::Op::Call) && (target == instruction.falseTarget) };
						const Known& leaving{ returning ? afterCall : known };
						for (std::size_t next{ 0 }; target && (next < function.blocks.size()); ++next)
						{
							if (function.blocks[next].id != *target)
							{
								continue;
							}
							if (!entry[next])
							{
								entry[next] = leaving;
								worklist.push_back(next);
								continue;
							}
							bool lost{ false };
							for (std::size_t value{ 0 }; value < known.size(); ++value)
							{
								auto& held{ (*entry[next])[value] };
								if (held && (held != leaving[value]))
								{
									held = std::nullopt;
									lost = true;
								}
							}
							if (lost)
							{
								worklist.push_back(next);
							}
						}
					}
				}
			}
			return entry;
		}
	} // namespace

	[[nodiscard]] bool ConstantFolding::Run(ir::Function& function)
	{
		if (function.blocks.empty())
		{
			return false;
		}
		auto entry{ Propagate(function) };
		bool changed{ false };

		for (std::size_t block{ 0 }; block < function.blocks.size(); ++block)
		{
			auto& reached{ entry[block] };
			if (!reached.has_value())
			{
				continue;
			}
			Known& known{ *reached };
			for (auto& instruction : function.blocks[block].instrs)
			{
				const auto constant{ instruction.output ? Evaluate(instruction, known) : std::nullopt };
				if (constant && (instruction.op != ir::Op::Const))
				{
					instruction.op = ir::Op::Const;
					instruction.constVal = constant;
					instruction.cmpKind = std::nullopt;
					instruction.inputs.clear();
					changed = true;
				}
				Apply(instruction, known);
			}
		}

		// A value's own constant ignores control flow, so only a value with one constant writer may keep it.
		const auto writers{ CountWriters(function) };
		std::vector<std::optional<ir::Constant>> only(function.values.size());
		for (const auto& block : function.blocks)
		{
			for (const auto& instruction : block.instrs)
			{
				if (instruction.output && (instruction.op == ir::Op::Const) && (writers[instruction.output->value] == 1))
				{
					only[instruction.output->value] = instruction.constVal;
				}
			}
		}
		for (std::size_t value{ 0 }; value < function.values.size(); ++value)
		{
			if ((writers[value] != 0) && (function.values[value].constant != only[value]))
			{
				function.values[value].constant = only[value];
				changed = true;
			}
		}
		return changed;
	}
} // namespace asmstudio
