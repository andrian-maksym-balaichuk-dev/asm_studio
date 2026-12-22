#include <asmstudio/ir/Liveness.h>

#include <unordered_map>

namespace asmstudio::ir
{
	void StepBackward(const Instr& instr, ValueSet& live)
	{
		if (instr.output && (instr.output->value < live.size()))
		{
			live[instr.output->value] = false;
		}
		for (const ValueId input : instr.inputs)
		{
			if (input.value < live.size())
			{
				live[input.value] = true;
			}
		}
	}

	std::vector<ValueSet> LiveOut(const Function& function)
	{
		std::unordered_map<std::uint32_t, std::size_t> indexOf{};
		for (std::size_t block{ 0 }; block < function.blocks.size(); ++block)
		{
			indexOf.emplace(function.blocks[block].id.value, block);
		}

		const ValueSet none(function.values.size(), false);
		// With local calls a Ret comes back to code that may read anything, so everything read anywhere survives it.
		ValueSet afterReturn{ none };
		if (function.HasLocalCalls())
		{
			for (const Block& block : function.blocks)
			{
				for (const Instr& instr : block.instrs)
				{
					for (const ValueId input : instr.inputs) { afterReturn[input.value] = true; }
				}
			}
		}
		std::vector<ValueSet> liveOut(function.blocks.size(), none);
		std::vector<ValueSet> liveIn(function.blocks.size(), none);

		bool changed{ true };
		while (changed)
		{
			changed = false;
			// Backwards, because most edges point forwards.
			for (std::size_t block{ function.blocks.size() }; block > 0;)
			{
				--block;
				const auto& instrs{ function.blocks[block].instrs };

				ValueSet out{ (!instrs.empty() && (instrs.back().op == Op::Ret)) ? afterReturn : none };
				for (const Instr& instr : instrs)
				{
					for (const auto target : { instr.trueTarget, instr.falseTarget })
					{
						if (!target)
						{
							continue;
						}
						if (const auto found{ indexOf.find(target->value) }; found != indexOf.end())
						{
							for (std::size_t value{ 0 }; value < out.size(); ++value)
							{
								out[value] = out[value] || liveIn[found->second][value];
							}
						}
					}
				}

				ValueSet in{ out };
				for (auto instr{ instrs.rbegin() }; instr != instrs.rend(); ++instr) { StepBackward(*instr, in); }

				changed = changed || (in != liveIn[block]) || (out != liveOut[block]);
				liveIn[block] = std::move(in);
				liveOut[block] = std::move(out);
			}
		}
		return liveOut;
	}
} // namespace asmstudio::ir
