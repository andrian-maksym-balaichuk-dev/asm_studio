#include <asmstudio/ir/Liveness.h>
#include <asmstudio/opt/Optimizer.h>

#include <algorithm>

namespace asmstudio
{
	namespace
	{
		// True when running the instruction can do more than write its output.
		[[nodiscard]] bool HasEffect(const ir::Instr& instruction, const ir::Function& function) noexcept
		{
			switch (instruction.op)
			{
			case ir::Op::Ret:
			case ir::Op::Jmp:
			case ir::Op::BrTrue:
			case ir::Op::Call:
			case ir::Op::Store:
			case ir::Op::Load:
			case ir::Op::Push:
			case ir::Op::Pop: return true;
			case ir::Op::Div:
			case ir::Op::Mod: {
				// It can fail unless the divisor is certainly not zero.
				if (instruction.inputs.size() < 2)
				{
					return true;
				}
				const auto& divisor{ function.values[instruction.inputs[1].value].constant };
				return !divisor || (*divisor == ir::Constant{ std::int64_t{ 0 } }) ||
				    (*divisor == ir::Constant{ std::uint64_t{ 0 } });
			}
			case ir::Op::Const:
			case ir::Op::Copy:
			case ir::Op::Add:
			case ir::Op::Sub:
			case ir::Op::Mul:
			case ir::Op::And:
			case ir::Op::Or:
			case ir::Op::Xor:
			case ir::Op::Shl:
			case ir::Op::Shr:
			case ir::Op::Neg:
			case ir::Op::Not:
			case ir::Op::Cmp: return false;
			}
			return true;
		}
	} // namespace

	[[nodiscard]] bool DeadCodeElim::Run(ir::Function& function)
	{
		const auto liveOut{ ir::LiveOut(function) };
		bool changed{ false };

		for (std::size_t block{ 0 }; block < function.blocks.size(); ++block)
		{
			auto& instrs{ function.blocks[block].instrs };
			ir::ValueSet live{ liveOut[block] };
			std::vector<ir::Instr> kept{};
			kept.reserve(instrs.size());

			for (auto instruction{ instrs.rbegin() }; instruction != instrs.rend(); ++instruction)
			{
				if (instruction->output && !live[instruction->output->value] && !HasEffect(*instruction, function))
				{
					changed = true;
					continue;
				}
				ir::StepBackward(*instruction, live);
				kept.push_back(std::move(*instruction));
			}
			std::ranges::reverse(kept);
			instrs = std::move(kept);
		}
		return changed;
	}
} // namespace asmstudio
