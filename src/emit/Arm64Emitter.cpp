#include <asmstudio/emit/Arm64Emitter.h>

#include <asmstudio/support/Overloaded.h>

#include <set>
#include <sstream>
#include <string>
#include <unordered_map>

namespace asmstudio
{
	namespace
	{
		// Register allocator — maps ValueId → ARM64 scratch register (x9-x15).
		struct RegAlloc
		{
			static constexpr std::array KScratchRegisters{ "x9", "x10", "x11", "x12", "x13", "x14", "x15" };

			std::unordered_map<uint32_t, std::string> registerMap;
			std::set<std::string> usedRegisters;
			std::size_t nextRegisterIndex{ 0 };

			std::string Alloc(ValueId valueId)
			{
				auto [it, inserted]{ registerMap.try_emplace(valueId.value, std::string{}) };
				if (inserted)
				{
					it->second = (nextRegisterIndex < KScratchRegisters.size()) ?
					    KScratchRegisters[nextRegisterIndex++] :
					    "x" + std::to_string(16 + nextRegisterIndex++);
				}
				usedRegisters.insert(it->second);
				return it->second;
			}

			[[nodiscard]] std::string Get(ValueId valueId) const
			{
				const auto it{ registerMap.find(valueId.value) };
				return (it != registerMap.end()) ? it->second : "x9";
			}
		};

		[[nodiscard]] std::string FmtImmediate(const ir::Constant& constant)
		{
			return std::visit(
			    Overloaded{
			        [](const bool value) -> std::string { return value ? "#1" : "#0"; },
			        [](const int64_t value) -> std::string { return "#" + std::to_string(value); },
			        [](const uint64_t value) -> std::string { return "#" + std::to_string(value); },
			        [](const double value) -> std::string { return "#" + std::to_string(value); },
			    },
			    constant);
		}

		[[nodiscard]] std::string_view CmpSuffix(CmpKind kind) noexcept
		{
			switch (kind)
			{
			case CmpKind::Lt: return "lt";
			case CmpKind::Le: return "le";
			case CmpKind::Eq: return "eq";
			case CmpKind::Ne: return "ne";
			case CmpKind::Ge: return "ge";
			case CmpKind::Gt: return "gt";
			}
			return "ne";
		}

		[[nodiscard]] std::string_view Arm64BinaryOpMnemonic(ir::Op opcode) noexcept
		{
			switch (opcode)
			{
			case ir::Op::Add: return "add";
			case ir::Op::Sub: return "sub";
			case ir::Op::And: return "and";
			case ir::Op::Or: return "orr";
			case ir::Op::Xor: return "eor";
			case ir::Op::Shl: return "lsl";
			case ir::Op::Shr: return "asr";
			case ir::Op::Const:
			case ir::Op::Copy:
			case ir::Op::Mul:
			case ir::Op::Div:
			case ir::Op::Mod:
			case ir::Op::Neg:
			case ir::Op::Not:
			case ir::Op::Cmp:
			case ir::Op::Jmp:
			case ir::Op::BrTrue:
			case ir::Op::Call:
			case ir::Op::Ret:
			case ir::Op::Load:
			case ir::Op::Store:
			case ir::Op::Push:
			case ir::Op::Pop:
			default: return "";
			}
		}

		// Build block-id → sequential-index map (used for GAS local label numbering).
		[[nodiscard]] std::unordered_map<uint32_t, std::size_t> BuildBlockIndexMap(const ir::Function& function)
		{
			std::unordered_map<uint32_t, std::size_t> blockIndexMap{};
			for (std::size_t index{ 0 }; index < function.blocks.size(); ++index)
			{
				blockIndexMap[function.blocks[index].id.value] = index;
			}
			return blockIndexMap;
		}

		// Return "Nb" (backward) or "Nf" (forward) for a branch from currentBlockIndex → targetBlockIndex.
		[[nodiscard]] std::string GasLabel(std::size_t targetBlockIndex, std::size_t currentBlockIndex)
		{
			return (targetBlockIndex <= currentBlockIndex) ? std::to_string(targetBlockIndex) + "b" :
			                                                 std::to_string(targetBlockIndex) + "f";
		}

		void EmitInstruction(
		    std::ostringstream& outputStream,
		    const ir::Instr& instruction,
		    const std::unordered_map<uint32_t, std::size_t>& blockIndexMap,
		    std::size_t currentBlockIndex,
		    RegAlloc& registerAllocator,
		    Arm64Platform platform)
		{
			switch (instruction.op)
			{
			case ir::Op::Const: {
				if (!instruction.output || !instruction.constVal)
				{
					break;
				}
				outputStream << "    \"    mov " << registerAllocator.Alloc(*instruction.output) << ", "
				             << FmtImmediate(*instruction.constVal) << "\\n\"\n";
				break;
			}
			case ir::Op::Copy: {
				if (!instruction.output || instruction.inputs.empty())
				{
					break;
				}
				outputStream << "    \"    mov " << registerAllocator.Alloc(*instruction.output) << ", "
				             << registerAllocator.Get(instruction.inputs[0]) << "\\n\"\n";
				break;
			}
			case ir::Op::Add:
			case ir::Op::Sub:
			case ir::Op::And:
			case ir::Op::Or:
			case ir::Op::Xor:
			case ir::Op::Shl:
			case ir::Op::Shr: {
				if (!instruction.output || instruction.inputs.size() < 2)
				{
					break;
				}
				outputStream << "    \"    " << Arm64BinaryOpMnemonic(instruction.op) << " "
				             << registerAllocator.Alloc(*instruction.output) << ", "
				             << registerAllocator.Get(instruction.inputs[0]) << ", "
				             << registerAllocator.Get(instruction.inputs[1]) << "\\n\"\n";
				break;
			}
			case ir::Op::Mul: {
				if (!instruction.output || instruction.inputs.size() < 2)
				{
					break;
				}
				outputStream << "    \"    mul " << registerAllocator.Alloc(*instruction.output) << ", "
				             << registerAllocator.Get(instruction.inputs[0]) << ", "
				             << registerAllocator.Get(instruction.inputs[1]) << "\\n\"\n";
				break;
			}
			case ir::Op::Div: {
				if (!instruction.output || instruction.inputs.size() < 2)
				{
					break;
				}
				outputStream << "    \"    sdiv " << registerAllocator.Alloc(*instruction.output) << ", "
				             << registerAllocator.Get(instruction.inputs[0]) << ", "
				             << registerAllocator.Get(instruction.inputs[1]) << "\\n\"\n";
				break;
			}
			case ir::Op::Mod: {
				// sdiv dest, lhs, rhs  then  msub dest, dest, rhs, lhs  ≡  lhs - (lhs/rhs)*rhs
				if (!instruction.output || instruction.inputs.size() < 2)
				{
					break;
				}
				const std::string destRegister{ registerAllocator.Alloc(*instruction.output) };
				const std::string leftRegister{ registerAllocator.Get(instruction.inputs[0]) };
				const std::string rightRegister{ registerAllocator.Get(instruction.inputs[1]) };
				outputStream << "    \"    sdiv " << destRegister << ", " << leftRegister << ", " << rightRegister << "\\n\"\n";
				outputStream << "    \"    msub " << destRegister << ", " << destRegister << ", " << rightRegister
				             << ", " << leftRegister << "\\n\"\n";
				break;
			}
			case ir::Op::Neg: {
				if (!instruction.output || instruction.inputs.empty())
				{
					break;
				}
				outputStream << "    \"    neg " << registerAllocator.Alloc(*instruction.output) << ", "
				             << registerAllocator.Get(instruction.inputs[0]) << "\\n\"\n";
				break;
			}
			case ir::Op::Not: {
				if (!instruction.output || instruction.inputs.empty())
				{
					break;
				}
				outputStream << "    \"    mvn " << registerAllocator.Alloc(*instruction.output) << ", "
				             << registerAllocator.Get(instruction.inputs[0]) << "\\n\"\n";
				break;
			}
			case ir::Op::Cmp: {
				if (!instruction.output || instruction.inputs.size() < 2 || !instruction.cmpKind)
				{
					break;
				}
				const std::string destRegister{ registerAllocator.Alloc(*instruction.output) };
				outputStream << "    \"    cmp " << registerAllocator.Get(instruction.inputs[0]) << ", "
				             << registerAllocator.Get(instruction.inputs[1]) << "\\n\"\n";
				outputStream << "    \"    cset " << destRegister << ", " << CmpSuffix(*instruction.cmpKind) << "\\n\"\n";
				break;
			}
			case ir::Op::Jmp: {
				if (!instruction.trueTarget)
				{
					break;
				}
				outputStream << "    \"    b "
				             << GasLabel(blockIndexMap.at(instruction.trueTarget->value), currentBlockIndex) << "\\n\"\n";
				break;
			}
			case ir::Op::BrTrue: {
				if (instruction.inputs.empty())
				{
					break;
				}
				const std::string conditionRegister{ registerAllocator.Get(instruction.inputs[0]) };
				if (instruction.trueTarget)
				{
					outputStream << "    \"    cbnz " << conditionRegister << ", "
					             << GasLabel(blockIndexMap.at(instruction.trueTarget->value), currentBlockIndex) << "\\n\"\n";
				}
				if (instruction.falseTarget)
				{
					outputStream << "    \"    b "
					             << GasLabel(blockIndexMap.at(instruction.falseTarget->value), currentBlockIndex) << "\\n\"\n";
				}
				break;
			}
			case ir::Op::Call: {
				if (!instruction.callee)
				{
					break;
				}
				const std::string_view calleePrefix{ (platform == Arm64Platform::MacOs) ? "_" : "" };
				outputStream << "    \"    bl " << calleePrefix << *instruction.callee << "\\n\"\n";
				if (instruction.output)
				{
					const std::string destRegister{ registerAllocator.Alloc(*instruction.output) };
					if (destRegister != "x0")
					{
						outputStream << "    \"    mov " << destRegister << ", x0\\n\"\n";
					}
				}
				break;
			}
			case ir::Op::Ret: {
				if (!instruction.inputs.empty())
				{
					const std::string returnRegister{ registerAllocator.Get(instruction.inputs[0]) };
					if (returnRegister != "x0")
					{
						outputStream << "    \"    mov x0, " << returnRegister << "\\n\"\n";
					}
				}
				outputStream << "    \"    ret\\n\"\n";
				break;
			}
			case ir::Op::Load:
			case ir::Op::Store:
			case ir::Op::Push:
			case ir::Op::Pop: break; // not implemented in this tier
			}
		}

	} // namespace

	// ---------------------------------------------------------------------------
	// Public API.
	// ---------------------------------------------------------------------------

	std::string EmitArm64AsmVolatile(const ir::Function& function, Arm64Platform platform)
	{
		RegAlloc registerAllocator{};
		auto blockIndexMap{ BuildBlockIndexMap(function) };
		std::ostringstream outputStream{};

		std::string_view platformName{ "Windows" };
		if (platform == Arm64Platform::MacOs)
		{
			platformName = "macOS";
		}
		else if (platform == Arm64Platform::Linux)
		{
			platformName = "Linux";
		}

		outputStream << "// ARM64 (" << platformName << ") — fn: " << function.name << "\n";
		outputStream << "asm volatile(\n";
		outputStream << "    \"// fn: " << function.name << " [" << platformName << "]\\n\"\n";

		for (std::size_t blockIndex{ 0 }; blockIndex < function.blocks.size(); ++blockIndex)
		{
			const ir::Block& block{ function.blocks[blockIndex] };
			outputStream << "    \"" << blockIndex << ":  // " << block.name << "\\n\"\n";
			for (const auto& instruction : block.instrs)
			{
				EmitInstruction(outputStream, instruction, blockIndexMap, blockIndex, registerAllocator, platform);
			}
		}

		// Clobber list: all allocated registers + x0, cc, memory.
		std::set<std::string> clobbers(registerAllocator.usedRegisters.begin(), registerAllocator.usedRegisters.end());
		clobbers.insert("x0");
		clobbers.insert("cc");
		clobbers.insert("memory");

		outputStream << "    :\n    :\n    : ";
		bool isFirstClobber{ true };
		for (const auto& clobber : clobbers)
		{
			if (!isFirstClobber)
			{
				outputStream << ", ";
			}
			outputStream << "\"" << clobber << "\"";
			isFirstClobber = false;
		}
		outputStream << "\n);\n";

		return outputStream.str();
	}

	std::string EmitArm64AsmVolatile(const ir::Module& module, Arm64Platform platform)
	{
		std::ostringstream outputStream{};
		outputStream << "// ARM64 asm volatile — module: " << module.name << "\n\n";
		for (const auto& function : module.functions)
		{
			outputStream << EmitArm64AsmVolatile(function, platform) << '\n';
		}
		return outputStream.str();
	}

} // namespace asmstudio
