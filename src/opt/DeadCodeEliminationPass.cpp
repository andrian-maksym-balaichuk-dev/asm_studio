#include <asmstudio/opt/Optimizer.h>
#include <vector>

#include <unordered_set>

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

	[[nodiscard]] bool DeadCodeElim::Run(ir::Function& function) const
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
				return usedValueIds.find(instruction.output->value) == usedValueIds.end();
			});

			if (block.instrs.size() != previousInstructionCount)
			{
				changed = true;
			}
		}
		return changed;
	}
} // namespace asmstudio
