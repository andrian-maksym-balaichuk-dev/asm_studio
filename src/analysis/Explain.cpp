#include <asmstudio/analysis/Explain.h>

#include <sstream>

namespace asmstudio
{
	namespace
	{
		[[nodiscard]] std::size_t CountLoops(const ir::Function& function) noexcept
		{
			// A back-edge (jump to a block with an equal or smaller index) indicates a loop.
			std::size_t loopCount{ 0 };
			for (const auto& block : function.blocks)
			{
				for (const auto& instruction : block.instrs)
				{
					if (instruction.trueTarget && instruction.trueTarget->value <= block.id.value)
					{
						++loopCount;
					}
				}
			}
			return loopCount;
		}

		[[nodiscard]] std::size_t CountBranches(const ir::Function& function) noexcept
		{
			std::size_t branchCount{ 0 };
			for (const auto& block : function.blocks)
			{
				for (const auto& instruction : block.instrs)
				{
					if (instruction.op == ir::Op::BrTrue)
					{
						++branchCount;
					}
				}
			}
			return branchCount;
		}

		[[nodiscard]] bool HasReturnInstruction(const ir::Function& function) noexcept
		{
			for (const auto& block : function.blocks)
			{
				for (const auto& instruction : block.instrs)
				{
					if (instruction.IsTerminator() && instruction.op == ir::Op::Ret)
					{
						return true;
					}
				}
			}
			return false;
		}

		[[nodiscard]] bool ReturnsValue(const ir::Function& function) noexcept
		{
			for (const auto& block : function.blocks)
			{
				for (const auto& instruction : block.instrs)
				{
					if (instruction.op == ir::Op::Ret && !instruction.inputs.empty())
					{
						return true;
					}
				}
			}
			return false;
		}

		struct InstructionCounts
		{
			std::size_t arithmetic{ 0 };
			std::size_t comparisons{ 0 };
			std::size_t calls{ 0 };
			std::size_t memoryLoads{ 0 };
			std::size_t memoryStores{ 0 };
		};

		[[nodiscard]] InstructionCounts CountInstructionTypes(const ir::Function& function) noexcept
		{
			InstructionCounts counts{};
			for (const auto& block : function.blocks)
			{
				for (const auto& instruction : block.instrs)
				{
					if (instruction.IsArithmetic())
					{
						++counts.arithmetic;
						continue;
					}

					switch (instruction.op)
					{
					case ir::Op::Cmp: ++counts.comparisons; break;
					case ir::Op::Call: ++counts.calls; break;
					case ir::Op::Load: ++counts.memoryLoads; break;
					case ir::Op::Store: ++counts.memoryStores; break;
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
					case ir::Op::Jmp:
					case ir::Op::BrTrue:
					case ir::Op::Ret:
					case ir::Op::Push:
					case ir::Op::Pop:
					default: break;
					}
				}
			}
			return counts;
		}

	} // namespace

	std::string Explain(const ir::Function& function)
	{
		std::ostringstream output{};
		output << "Function '" << function.name << "':\n";
		output << "  blocks    : " << function.blocks.size() << '\n';
		output << "  values    : " << function.values.size() << '\n';

		const std::size_t loopCount{ CountLoops(function) };
		const std::size_t branchCount{ CountBranches(function) };

		if (loopCount == 0 && branchCount == 0)
		{
			output << "  structure : linear (no control flow)\n";
		}
		else
		{
			if (loopCount > 0)
			{
				output << "  loops     : " << loopCount << " (back-edge count)\n";
			}
			if (branchCount > 0)
			{
				output << "  branches  : " << branchCount << " conditional branch(es)\n";
			}
		}

		if (HasReturnInstruction(function))
		{
			output << (ReturnsValue(function) ? "  returns   : value\n" : "  returns   : void\n");
		}
		else
		{
			output << "  returns   : falls through (no explicit ret)\n";
		}

		const auto [arithmetic, comparisons, calls, memoryLoads, memoryStores]{ CountInstructionTypes(function) };
		if (arithmetic > 0)
		{
			output << "  arithmetic: " << arithmetic << " operation(s)\n";
		}
		if (comparisons > 0)
		{
			output << "  comparisons: " << comparisons << '\n';
		}
		if (calls > 0)
		{
			output << "  calls     : " << calls << " function call(s)\n";
		}
		if (memoryLoads > 0)
		{
			output << "  memory loads : " << memoryLoads << '\n';
		}
		if (memoryStores > 0)
		{
			output << "  memory stores: " << memoryStores << '\n';
		}

		return output.str();
	}

	std::string Explain(const ir::Module& module)
	{
		std::ostringstream output{};
		output << "Module '" << module.name << "' — " << module.functions.size() << " function(s)\n\n";

		for (const auto& function : module.functions) { output << Explain(function) << '\n'; }

		return output.str();
	}

} // namespace asmstudio
