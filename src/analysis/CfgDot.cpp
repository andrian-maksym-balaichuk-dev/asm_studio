#include <asmstudio/analysis/CfgDot.h>

#include <sstream>
#include <string>

namespace asmstudio
{

	namespace
	{

		[[nodiscard]] std::string BlockNodeId(std::string_view functionName, BlockId blockId)
		{
			return std::string(functionName) + "_blk_" + std::to_string(blockId.value);
		}

		[[nodiscard]] std::string EscapeDotLabel(std::string_view text)
		{
			std::string escaped{};
			for (const char character : text)
			{
				if (character == '"')
				{
					escaped += "\\\"";
				}
				else
				{
					escaped += character;
				}
			}
			return escaped;
		}

		[[nodiscard]] std::string BuildBlockLabel(const ir::Block& block)
		{
			std::ostringstream labelStream{};
			labelStream << block.name << "\\l";
			for (const auto& instruction : block.instrs)
			{
				if (instruction.output)
				{
					labelStream << "v" << instruction.output->value << " = ";
				}
				labelStream << instruction.OpName();
				labelStream << "\\l";
			}
			return EscapeDotLabel(labelStream.str());
		}

		void EmitFunctionSubgraph(std::ostringstream& outputStream, const ir::Function& function)
		{
			outputStream << "  subgraph cluster_" << function.name << " {\n";
			outputStream << "    label=\"" << function.name << "\";\n";
			outputStream << "    style=filled; fillcolor=lightgrey;\n\n";

			for (const auto& block : function.blocks)
			{
				const std::string nodeIdentifier{ BlockNodeId(function.name, block.id) };
				outputStream << "    \"" << nodeIdentifier << "\" [shape=box, style=filled, fillcolor=white, "
				             << "label=\"" << BuildBlockLabel(block) << "\", align=left];\n";
			}
			outputStream << "\n";

			for (const auto& block : function.blocks)
			{
				const std::string sourceNodeId{ BlockNodeId(function.name, block.id) };
				for (const auto& instruction : block.instrs)
				{
					if (instruction.trueTarget)
					{
						const std::string destNodeId{ BlockNodeId(function.name, *instruction.trueTarget) };
						std::string edgeLabel{ (instruction.op == ir::Op::BrTrue) ? "T" : "" };
						if (instruction.op == ir::Op::Call)
						{
							edgeLabel = "call";
						}
						outputStream << "    \"" << sourceNodeId << "\" -> \"" << destNodeId << "\"";
						if (!edgeLabel.empty())
						{
							outputStream << " [label=\"" << edgeLabel << "\"]";
						}
						outputStream << ";\n";
					}
					if (instruction.falseTarget)
					{
						const std::string destNodeId{ BlockNodeId(function.name, *instruction.falseTarget) };
						outputStream << "    \"" << sourceNodeId << "\" -> \"" << destNodeId << "\" [label=\""
						             << ((instruction.op == ir::Op::Call) ? "return to" : "F") << "\"];\n";
					}
				}
			}
			outputStream << "  }\n";
		}
	} // namespace

	std::string ToDot(const ir::Function& function)
	{
		std::ostringstream outputStream{};
		outputStream << "digraph " << function.name << " {\n";
		outputStream << "  rankdir=TB;\n";
		EmitFunctionSubgraph(outputStream, function);
		outputStream << "}\n";
		return outputStream.str();
	}

	std::string ToDot(const ir::Module& module)
	{
		std::ostringstream outputStream{};
		outputStream << "digraph " << module.name << " {\n";
		outputStream << "  rankdir=TB;\n";
		for (const auto& function : module.functions) { EmitFunctionSubgraph(outputStream, function); }
		outputStream << "}\n";
		return outputStream.str();
	}
} // namespace asmstudio
