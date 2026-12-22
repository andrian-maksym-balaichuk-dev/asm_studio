#include <asmstudio/emit/PseudoEmitter.h>

#include <asmstudio/support/Overloaded.h>

#include <sstream>
#include <string>

namespace asmstudio
{
	namespace
	{
		[[nodiscard]] std::string FmtValue(const ValueId valueId)
		{
			return "v" + std::to_string(valueId.value);
		}

		[[nodiscard]] std::string FmtBlock(const BlockId blockId)
		{
			return ".blk_" + std::to_string(blockId.value);
		}

		[[nodiscard]] std::string FmtConstant(const ir::Constant& constant)
		{
			return std::visit(
			    Overloaded{
			        [](const bool value) -> std::string { return value ? "true" : "false"; },
			        [](const int64_t value) -> std::string { return std::to_string(value); },
			        [](const uint64_t value) -> std::string { return std::to_string(value); },
			        [](const double value) -> std::string { return std::to_string(value); },
			    },
			    constant);
		}

		void EmitInstruction(std::ostringstream& outputStream, const ir::Instr& instruction, const ir::Function& function)
		{
			outputStream << "    ";
			if (instruction.output)
			{
				outputStream << FmtValue(*instruction.output) << " = ";
			}

			outputStream << instruction.OpName();

			if (instruction.cmpKind)
			{
				outputStream << '.' << CmpKindName(*instruction.cmpKind);
			}

			if (instruction.constVal)
			{
				outputStream << ' ' << FmtConstant(*instruction.constVal);
			}

			if (instruction.callee)
			{
				outputStream << ' ' << *instruction.callee;
			}

			for (const auto inputValueId : instruction.inputs) { outputStream << ' ' << FmtValue(inputValueId); }

			if (instruction.trueTarget)
			{
				outputStream << ' ' << FmtBlock(*instruction.trueTarget);
			}
			if (instruction.falseTarget)
			{
				outputStream << " else " << FmtBlock(*instruction.falseTarget);
			}

			if (instruction.output && instruction.output->value < function.values.size())
			{
				outputStream << "   ; " << DataTypeName(function.values[instruction.output->value].type);
			}

			outputStream << '\n';
		}
	} // namespace

	std::string EmitPseudoAsm(const ir::Function& function)
	{
		std::ostringstream outputStream{};
		outputStream << function.name << ":\n";

		for (const auto& [name, id, instrs] : function.blocks)
		{
			outputStream << FmtBlock(id) << ": ; " << name << '\n';
			for (const auto& instruction : instrs) { EmitInstruction(outputStream, instruction, function); }
		}
		return outputStream.str();
	}

	std::string EmitPseudoAsm(const ir::Module& module)
	{
		std::ostringstream outputStream{};
		outputStream << "; Module: " << module.name << "\n\n";

		for (const auto& function : module.functions) { outputStream << EmitPseudoAsm(function) << '\n'; }

		return outputStream.str();
	}

} // namespace asmstudio
