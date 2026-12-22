#include <asmstudio/ir/Module.h>

#include <algorithm>
#include <format>
#include <iterator>

namespace asmstudio::ir
{
	namespace
	{
		template <typename Self>
		auto FindBlockIn(Self& function, const BlockId blockId) noexcept -> decltype(function.blocks.data())
		{
			if (!function.blockIndex.empty())
			{
				const auto it{ function.blockIndex.find(blockId.value) };
				if ((it == function.blockIndex.end()) || (it->second >= function.blocks.size()))
				{
					return nullptr;
				}
				return &function.blocks[it->second];
			}
			const auto it{ std::ranges::find(function.blocks, blockId, &Block::id) };
			return (it != function.blocks.end()) ? &*it : nullptr;
		}
	} // namespace

	const Block* Function::FindBlock(const BlockId blockId) const noexcept
	{
		return FindBlockIn(*this, blockId);
	}

	Block* Function::FindBlock(const BlockId blockId) noexcept
	{
		return FindBlockIn(*this, blockId);
	}

	void Function::RebuildBlockIndex()
	{
		blockIndex.clear();
		blockIndex.reserve(blocks.size());
		for (std::size_t i{ 0 }; i < blocks.size(); ++i) { blockIndex.emplace(blocks[i].id.value, i); }
	}

	const Function* Module::FindFunction(std::string_view functionName) const noexcept
	{
		const auto it{ std::ranges::find(functions, functionName, &Function::name) };
		return (it != functions.end()) ? &*it : nullptr;
	}

	Function* Module::FindFunction(std::string_view functionName) noexcept
	{
		const auto it{ std::ranges::find(functions, functionName, &Function::name) };
		return (it != functions.end()) ? &*it : nullptr;
	}

	std::string ToText(const Module& module)
	{
		std::string text{};
		const auto out{ std::back_inserter(text) };
		for (const Function& function : module.functions)
		{
			std::format_to(out, "fn {}:\n", function.name);
			for (const Block& block : function.blocks)
			{
				std::format_to(out, "  .{} (blk_{}):\n", block.name, block.id.value);
				for (const Instr& instruction : block.instrs)
				{
					text += "    ";
					if (instruction.output)
					{
						std::format_to(out, "v{} = ", instruction.output->value);
					}
					text += instruction.OpName();
					if (instruction.cmpKind)
					{
						std::format_to(out, ".{}", CmpKindName(*instruction.cmpKind));
					}
					for (const ValueId input : instruction.inputs)
					{
						std::format_to(out, " v{}", input.value);
					}
					if (instruction.constVal)
					{
						std::visit([&out](const auto value) { std::format_to(out, " {}", value); }, *instruction.constVal);
					}
					if (instruction.callee)
					{
						std::format_to(out, " {}", *instruction.callee);
					}
					if (instruction.trueTarget)
					{
						std::format_to(out, " -> blk_{}", instruction.trueTarget->value);
					}
					if (instruction.falseTarget)
					{
						std::format_to(out, " else blk_{}", instruction.falseTarget->value);
					}
					text += '\n';
				}
			}
		}
		return text;
	}
} // namespace asmstudio::ir
