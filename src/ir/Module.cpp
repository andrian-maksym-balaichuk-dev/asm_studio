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

		void AppendInstruction(std::string& text, const Instr& instruction)
		{
			const auto out{ std::back_inserter(text) };
			text += "    ";
			if (const auto& output{ instruction.output })
			{
				std::format_to(out, "v{} = ", output->value);
			}
			text += instruction.OpName();
			if (const auto& kind{ instruction.cmpKind })
			{
				std::format_to(out, ".{}", CmpKindName(*kind));
			}
			for (const ValueId input : instruction.inputs) { std::format_to(out, " v{}", input.value); }
			if (const auto& constant{ instruction.constVal })
			{
				std::visit([&out](const auto value) { std::format_to(out, " {}", value); }, *constant);
			}
			if (const auto& callee{ instruction.callee })
			{
				std::format_to(out, " {}", *callee);
			}
			if (const auto& target{ instruction.trueTarget })
			{
				std::format_to(out, " -> blk_{}", target->value);
			}
			if (const auto& target{ instruction.falseTarget })
			{
				std::format_to(out, " else blk_{}", target->value);
			}
			text += '\n';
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

	bool Function::HasLocalCalls() const noexcept
	{
		return std::ranges::any_of(blocks, [](const Block& block) {
			return std::ranges::any_of(block.instrs, [](const Instr& instruction) {
				return (instruction.op == Op::Call) && instruction.trueTarget.has_value();
			});
		});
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
		for (const Function& function : module.functions)
		{
			text += std::format("fn {}:\n", function.name);
			for (const Block& block : function.blocks)
			{
				text += std::format("  .{} (blk_{}):\n", block.name, block.id.value);
				for (const Instr& instruction : block.instrs) { AppendInstruction(text, instruction); }
			}
		}
		return text;
	}
} // namespace asmstudio::ir
