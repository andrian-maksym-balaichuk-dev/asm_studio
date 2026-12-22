#include <asmstudio/opt/Optimizer.h>

#include <unordered_set>
#include <vector>

namespace asmstudio
{
	namespace
	{
		[[nodiscard]] bool IsNonElidableOp(ir::Op opcode) noexcept
		{
			switch (opcode)
			{
			case ir::Op::Ret:
			case ir::Op::Jmp:
			case ir::Op::BrTrue:
			case ir::Op::Call:
			case ir::Op::Store: return true;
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
			case ir::Op::Neg:
			case ir::Op::Not:
			case ir::Op::Cmp:
			case ir::Op::Load:
			default: return false;
			}
		}

		[[nodiscard]] std::unordered_set<std::uint32_t> CollectUsedValueIds(const ir::Function& function)
		{
			std::unordered_set<std::uint32_t> usedValueIds{};
			for (const auto& block : function.blocks)
			{
				for (const auto& instruction : block.instrs)
				{
					for (const auto inputId : instruction.inputs) { usedValueIds.insert(inputId.value); }
				}
			}
			return usedValueIds;
		}
	} // namespace

	[[nodiscard]] bool DeadCodeElim::Run(ir::Function& function)
	{
		const auto usedValueIds{ CollectUsedValueIds(function) };

		bool changed{ false };

		for (auto& block : function.blocks)
		{
			const auto previousInstructionCount{ block.instrs.size() };

			std::erase_if(block.instrs, [&](const ir::Instr& instruction) {
				if (!instruction.output)
				{
					return false;
				}
				if (IsNonElidableOp(instruction.op))
				{
					return false;
				}
				return !usedValueIds.contains(instruction.output->value);
			});

			if (block.instrs.size() != previousInstructionCount)
			{
				changed = true;
			}
		}
		return changed;
	}
} // namespace asmstudio
