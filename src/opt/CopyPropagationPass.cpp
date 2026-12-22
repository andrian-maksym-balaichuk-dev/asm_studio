#include <asmstudio/opt/Optimizer.h>

#include <unordered_map>
#include <vector>

namespace asmstudio
{
	namespace
	{
		// Within a block, read the source of a copy instead of the copy.
		[[nodiscard]] bool Forward(ir::Block& block)
		{
			bool changed{ false };
			std::unordered_map<std::uint32_t, ValueId> sourceOf{};

			for (auto& instruction : block.instrs)
			{
				for (ValueId& input : instruction.inputs)
				{
					if (const auto found{ sourceOf.find(input.value) }; found != sourceOf.end())
					{
						input = found->second;
						changed = true;
					}
				}
				const auto output{ instruction.output };
				if (!output.has_value())
				{
					continue;
				}
				const std::uint32_t written{ output->value };
				sourceOf.erase(written);
				std::erase_if(sourceOf, [written](const auto& entry) { return entry.second.value == written; });
				if ((instruction.op == ir::Op::Copy) && !instruction.inputs.empty() && (instruction.inputs[0].value != written))
				{
					sourceOf.emplace(written, instruction.inputs[0]);
				}
			}

			changed = (std::erase_if(
			               block.instrs,
			               [](const ir::Instr& instruction) {
				               return (instruction.op == ir::Op::Copy) && !instruction.inputs.empty() &&
				                   (instruction.output == instruction.inputs[0]);
			               }) > 0) ||
			    changed;
			return changed;
		}

		// "t = a + b; d = copy t" becomes "d = a + b" when nothing else touches t.
		[[nodiscard]] bool Merge(ir::Function& function)
		{
			std::vector<std::size_t> writers(function.values.size(), 0);
			std::vector<std::size_t> readers(function.values.size(), 0);
			for (const auto& block : function.blocks)
			{
				for (const auto& instruction : block.instrs)
				{
					if (instruction.output)
					{
						++writers[instruction.output->value];
					}
					for (const ValueId input : instruction.inputs) { ++readers[input.value]; }
				}
			}

			bool changed{ false };
			for (auto& block : function.blocks)
			{
				for (std::size_t index{ 1 }; index < block.instrs.size(); ++index)
				{
					ir::Instr& producer{ block.instrs[index - 1] };
					const ir::Instr& copy{ block.instrs[index] };
					if ((copy.op != ir::Op::Copy) || copy.inputs.empty() || !copy.output || (producer.output != copy.inputs[0]))
					{
						continue;
					}
					const std::uint32_t temporary{ copy.inputs[0].value };
					if ((writers[temporary] != 1) || (readers[temporary] != 1) || !function.values[temporary].name.empty())
					{
						continue;
					}
					producer.output = copy.output;
					function.values[temporary].constant = std::nullopt;
					function.values[copy.output->value].constant = std::nullopt;
					block.instrs.erase(block.instrs.begin() + static_cast<std::ptrdiff_t>(index));
					changed = true;
				}
			}
			return changed;
		}
	} // namespace

	[[nodiscard]] bool CopyPropagation::Run(ir::Function& function)
	{
		bool changed{ false };
		for (auto& block : function.blocks) { changed = Forward(block) || changed; }
		return Merge(function) || changed;
	}
} // namespace asmstudio
