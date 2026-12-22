#include <asmstudio/sim/Simulator.h>

#include <asmstudio/support/Overloaded.h>

#include <algorithm>
#include <cmath>
#include <expected>
#include <functional>
#include <utility>

namespace asmstudio
{
	namespace
	{
		// Signed integers wrap like a register instead of overflowing.
		template <typename T, typename Operation>
		[[nodiscard]] T Wrapping(const T left, const T right, const Operation operation) noexcept
		{
			if constexpr (std::is_integral_v<T> && std::is_signed_v<T>)
			{
				using Unsigned = std::make_unsigned_t<T>;
				return static_cast<T>(operation(static_cast<Unsigned>(left), static_cast<Unsigned>(right)));
			}
			else
			{
				return static_cast<T>(operation(left, right));
			}
		}

		// INT_MIN / -1 overflows, so division by -1 is handled apart.
		template <typename T>
		[[nodiscard]] bool IsMinusOne(const T value) noexcept
		{
			if constexpr (std::is_integral_v<T> && std::is_signed_v<T>)
			{
				return value == T{ -1 };
			}
			else
			{
				return false;
			}
		}

		struct BinaryOpVisitor
		{
			ir::Op opcode;

			template <typename LeftType, typename RightType>
			[[nodiscard]] RegValue operator()(LeftType leftArg, RightType rightArg) const noexcept
			{
				using CommonType = std::common_type_t<LeftType, RightType>;
				const CommonType leftValue{ static_cast<CommonType>(leftArg) };
				const CommonType rightValue{ static_cast<CommonType>(rightArg) };

				switch (opcode)
				{
				case ir::Op::Add: return static_cast<LeftType>(Wrapping(leftValue, rightValue, std::plus<>{}));
				case ir::Op::Sub: return static_cast<LeftType>(Wrapping(leftValue, rightValue, std::minus<>{}));
				case ir::Op::Mul: return static_cast<LeftType>(Wrapping(leftValue, rightValue, std::multiplies<>{}));
				case ir::Op::Div:
					if (IsMinusOne(rightValue))
					{
						return static_cast<LeftType>(Wrapping(CommonType{}, leftValue, std::minus<>{}));
					}
					return static_cast<LeftType>(leftValue / rightValue); // caller ensures rightValue != 0
				case ir::Op::Mod:
					if constexpr (std::is_integral_v<CommonType>)
					{
						if (IsMinusOne(rightValue))
						{
							return static_cast<LeftType>(CommonType{});
						}
						return static_cast<LeftType>(leftValue % rightValue);
					}
					else
					{
						return static_cast<LeftType>(std::fmod(static_cast<double>(leftValue), static_cast<double>(rightValue)));
					}
				case ir::Op::And:
					if constexpr (std::is_integral_v<CommonType>)
					{
						return static_cast<LeftType>(leftValue & rightValue);
					}
					else
					{
						return leftArg;
					}
				case ir::Op::Or:
					if constexpr (std::is_integral_v<CommonType>)
					{
						return static_cast<LeftType>(leftValue | rightValue);
					}
					else
					{
						return leftArg;
					}
				case ir::Op::Xor:
					if constexpr (std::is_integral_v<CommonType>)
					{
						return static_cast<LeftType>(leftValue ^ rightValue);
					}
					else
					{
						return leftArg;
					}
				case ir::Op::Shl:
					if constexpr (std::is_integral_v<CommonType>)
					{
						return static_cast<LeftType>(leftValue << static_cast<int>(rightValue));
					}
					else
					{
						return leftArg;
					}
				case ir::Op::Shr:
					if constexpr (std::is_integral_v<CommonType>)
					{
						return static_cast<LeftType>(leftValue >> static_cast<int>(rightValue));
					}
					else
					{
						return leftArg;
					}
				case ir::Op::Const:
				case ir::Op::Copy:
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
				default: return leftArg;
				}
			}
		};

		[[nodiscard]] RegValue ApplyBinaryOp(ir::Op opcode, RegValue leftOperand, RegValue rightOperand) noexcept
		{
			return std::visit(BinaryOpVisitor{ opcode }, leftOperand, rightOperand);
		}

		[[nodiscard]] bool IsDivisionByZero(ir::Op opcode, RegValue divisor) noexcept
		{
			if (opcode != ir::Op::Div && opcode != ir::Op::Mod)
			{
				return false;
			}
			return std::visit(
			    Overloaded{
			        [](int64_t value) noexcept -> bool { return value == int64_t{ 0 }; },
			        [](uint64_t value) noexcept -> bool { return value == uint64_t{ 0 }; },
			        [](double) noexcept -> bool { return false; },
			        [](bool) noexcept -> bool { return false; },
			    },
			    divisor);
		}

		struct CompareVisitor
		{
			CmpKind kind;

			template <typename LeftType, typename RightType>
			[[nodiscard]] bool operator()(LeftType leftArg, RightType rightArg) const noexcept
			{
				using CommonType = std::common_type_t<LeftType, RightType>;
				const CommonType leftValue{ static_cast<CommonType>(leftArg) };
				const CommonType rightValue{ static_cast<CommonType>(rightArg) };
				switch (kind)
				{
				case CmpKind::Lt: return leftValue < rightValue;
				case CmpKind::Le: return leftValue <= rightValue;
				case CmpKind::Eq: return leftValue == rightValue;
				case CmpKind::Ne: return leftValue != rightValue;
				case CmpKind::Ge: return leftValue >= rightValue;
				case CmpKind::Gt: return leftValue > rightValue;
				}
				return false;
			}
		};

		[[nodiscard]] bool ApplyComparison(CmpKind kind, RegValue leftOperand, RegValue rightOperand) noexcept
		{
			return std::visit(CompareVisitor{ kind }, leftOperand, rightOperand);
		}

		[[nodiscard]] RegValue IrConstantToRegValue(const ir::Constant& constant) noexcept
		{
			return std::visit(
			    Overloaded{
			        [](int64_t value) noexcept -> RegValue { return value; },
			        [](uint64_t value) noexcept -> RegValue { return value; },
			        [](double value) noexcept -> RegValue { return value; },
			        [](bool value) noexcept -> RegValue { return value; },
			    },
			    constant);
		}

	} // namespace

	Simulator::Simulator(const ir::Module& module, std::size_t maxSteps, std::size_t maxCallDepth)
	: m_module{ module }, m_maxSteps{ maxSteps }, m_maxCallDepth{ maxCallDepth }
	{
		m_functionCache.reserve(m_module.functions.size());
		for (const auto& function : m_module.functions)
		{
			auto& functionCache{ m_functionCache[function.name] };
			functionCache.function = &function;
			functionCache.blockIndexById.reserve(function.blocks.size());
			for (std::size_t blockIndex{ 0 }; blockIndex < function.blocks.size(); ++blockIndex)
			{
				functionCache.blockIndexById.emplace(function.blocks[blockIndex].id, blockIndex);
			}
		}
	}

	void Simulator::Reset()
	{
		m_state = SimState{};
		m_history.clear();
		m_returns.clear();
		m_steps.clear();
		m_done = true;
		m_stepCount = 0;
	}

	std::expected<std::optional<RegValue>, SimError> Simulator::Run(std::string_view functionName)
	{
		if (const auto started{ Start(functionName) }; !started)
		{
			return std::unexpected(started.error());
		}

		while (!m_done)
		{
			if (!m_state.callStack.empty())
			{
				const SimFrame& frame{ m_state.callStack.back() };
				m_steps.push_back({ m_stepCount, frame.functionName, frame.block, frame.pc });
			}
			Snapshot();
			auto stepResult{ StepOne() };
			if (!stepResult)
			{
				return std::unexpected(stepResult.error());
			}

			++m_stepCount;
			if (m_stepCount > m_maxSteps)
			{
				return std::unexpected(SimError::MaxStepsExceeded);
			}
		}

		if (m_returns.empty())
		{
			return std::optional<RegValue>{};
		}
		return std::optional<RegValue>{ m_returns.back() };
	}

	std::expected<void, SimError> Simulator::Start(const std::string_view functionName)
	{
		const FunctionCache* functionCache{ FindFunctionCache(functionName) };
		if ((functionCache == nullptr) || (functionCache->function == nullptr))
		{
			return std::unexpected(SimError::UnknownFunction);
		}
		const ir::Function& function{ *functionCache->function };

		Reset();
		m_done = false;
		m_state.callStack.reserve(m_maxCallDepth);

		SimFrame initialFrame{};
		initialFrame.functionName = std::string{ function.name };
		initialFrame.values.resize(function.values.size());
		initialFrame.block = (function.EntryBlock() != nullptr) ? function.EntryBlock()->id : BlockId{ 0 };
		initialFrame.pc = 0;
		m_state.callStack.push_back(std::move(initialFrame));
		return {};
	}

	const ir::Instr* Simulator::NextInstruction() const noexcept
	{
		if (m_done || m_state.callStack.empty())
		{
			return nullptr;
		}
		const SimFrame& frame{ m_state.callStack.back() };
		const FunctionCache* functionCache{ FindFunctionCache(frame.functionName) };
		const ir::Block* block{ (functionCache != nullptr) ? FindBlock(*functionCache, frame.block) : nullptr };
		return ((block != nullptr) && (frame.pc < block->instrs.size())) ? &block->instrs[frame.pc] : nullptr;
	}

	std::expected<bool, SimError> Simulator::Step()
	{
		if (m_done)
		{
			return false;
		}
		Snapshot();
		return StepOne();
	}

	void Simulator::Rewind(std::size_t steps)
	{
		steps = std::min(steps, m_history.size());
		for (std::size_t stepIndex{ 0 }; stepIndex < steps; ++stepIndex) { m_history.pop_back(); }
		if (!m_history.empty())
		{
			m_state = m_history.back();
			m_done = false;
		}
	}

	std::vector<TraceStep> Simulator::Trace() const
	{
		return m_steps;
	}

	void Simulator::Snapshot()
	{
		if (!m_keepHistory)
		{
			return;
		}
		if (m_history.size() == MaxSnapshots)
		{
			m_history.pop_front();
		}
		m_history.push_back(m_state);
	}

	const Simulator::FunctionCache* Simulator::FindFunctionCache(std::string_view name) const noexcept
	{
		const auto it{ m_functionCache.find(name) };
		return (it != m_functionCache.end()) ? &it->second : nullptr;
	}

	const ir::Block* Simulator::FindBlock(const FunctionCache& cache, BlockId id) noexcept
	{
		const auto blockIt{ cache.blockIndexById.find(id) };
		if (blockIt == cache.blockIndexById.end() || blockIt->second >= cache.function->blocks.size())
		{
			return nullptr;
		}
		return &cache.function->blocks[blockIt->second];
	}

	Simulator::ValueResult Simulator::ReadValue(const SimFrame& frame, const ir::Function& function, ValueId valueId)
	{
		if (valueId.value < frame.values.size())
		{
			if (const auto& held{ frame.values[valueId.value] })
			{
				return *held;
			}
		}

		if (valueId.value < function.values.size())
		{
			const ir::Value& irValue{ function.values[valueId.value] };
			if (irValue.constant)
			{
				return IrConstantToRegValue(*irValue.constant);
			}
		}
		return std::unexpected(SimError::TypeMismatch);
	}

	void Simulator::WriteValue(SimFrame& frame, const ValueId valueId, RegValue newValue)
	{
		if (valueId.value >= frame.values.size())
		{
			frame.values.resize(valueId.value + 1U);
		}
		frame.values[valueId.value] = newValue;
	}

	Simulator::StepResult Simulator::StepOne()
	{
		if (m_state.callStack.empty())
		{
			m_done = true;
			return false;
		}
		if (m_state.callStack.size() > m_maxCallDepth)
		{
			return std::unexpected(SimError::StackOverflow);
		}

		SimFrame& frame{ m_state.callStack.back() };
		const FunctionCache* functionCache{ FindFunctionCache(frame.functionName) };
		if ((functionCache == nullptr) || (functionCache->function == nullptr))
		{
			return std::unexpected(SimError::UnknownFunction);
		}
		const ir::Function& function{ *functionCache->function };

		const ir::Block* currentBlock{ FindBlock(*functionCache, frame.block) };
		if (currentBlock == nullptr)
		{
			return std::unexpected(SimError::UnreachableInstruction);
		}

		// Block ended without a terminator — treat as implicit return.
		if (frame.pc >= currentBlock->instrs.size())
		{
			m_done = (m_state.callStack.size() == 1);
			if (!m_done)
			{
				m_state.callStack.pop_back();
			}
			return !m_done;
		}

		const ir::Instr& instruction{ currentBlock->instrs[frame.pc] };
		++frame.pc;

		switch (instruction.op)
		{
		case ir::Op::Const: return HandleConstOp(frame, instruction);
		case ir::Op::Copy: return HandleCopyOp(frame, instruction, function);
		case ir::Op::Add:
		case ir::Op::Sub:
		case ir::Op::Mul:
		case ir::Op::Div:
		case ir::Op::Mod:
		case ir::Op::And:
		case ir::Op::Or:
		case ir::Op::Xor:
		case ir::Op::Shl:
		case ir::Op::Shr: return HandleBinaryOp(frame, instruction, function);
		case ir::Op::Neg:
		case ir::Op::Not: return HandleUnaryOp(frame, instruction, function);
		case ir::Op::Cmp: return HandleCmpOp(frame, instruction, function);
		case ir::Op::Jmp: return HandleJumpOp(frame, instruction);
		case ir::Op::BrTrue: return HandleBranchOp(frame, instruction, function);
		case ir::Op::Call: return HandleCallOp(frame, instruction);
		case ir::Op::Ret: return HandleRetOp(frame, instruction, function);
		case ir::Op::Load:
		case ir::Op::Store:
		case ir::Op::Push:
		case ir::Op::Pop: return HandleMemoryOp(frame, instruction, function);
		}
		return !m_done;
	}

	Simulator::StepResult Simulator::HandleMemoryOp(SimFrame& frame, const ir::Instr& instruction, const ir::Function& function)
	{
		std::vector<RegValue> operands{};
		for (const ValueId input : instruction.inputs)
		{
			const auto value{ ReadValue(frame, function, input) };
			if (!value)
			{
				return std::unexpected(value.error());
			}
			operands.push_back(*value);
		}

		if (instruction.op == ir::Op::Push)
		{
			if (m_state.stack.size() == MaxStackValues)
			{
				return std::unexpected(SimError::StackOverflow);
			}
			m_state.stack.push_back(operands.at(0));
		}
		else if (instruction.op == ir::Op::Pop)
		{
			if (m_state.stack.empty())
			{
				return std::unexpected(SimError::StackUnderflow);
			}
			if (instruction.output)
			{
				WriteValue(frame, *instruction.output, m_state.stack.back());
			}
			m_state.stack.pop_back();
		}
		else
		{
			const auto* const address{ std::get_if<std::int64_t>(&operands.at(0)) };
			if ((address == nullptr) || (*address < 0) || (std::cmp_greater_equal(*address, MemoryWords)))
			{
				return std::unexpected(SimError::BadAddress);
			}
			const auto word{ static_cast<std::size_t>(*address) };
			if (instruction.op == ir::Op::Store)
			{
				m_state.memory.resize(std::max(m_state.memory.size(), word + 1), RegValue{ std::int64_t{ 0 } });
				m_state.memory[word] = operands.at(1);
			}
			else if (instruction.output)
			{
				WriteValue(frame, *instruction.output, (word < m_state.memory.size()) ? m_state.memory[word] : RegValue{ std::int64_t{ 0 } });
			}
		}
		return !m_done;
	}

	Simulator::StepResult Simulator::HandleConstOp(SimFrame& frame, const ir::Instr& instruction) const
	{
		if (instruction.output && instruction.constVal)
		{
			WriteValue(frame, *instruction.output, IrConstantToRegValue(*instruction.constVal));
		}
		return !m_done;
	}

	Simulator::StepResult Simulator::HandleCopyOp(SimFrame& frame, const ir::Instr& instruction, const ir::Function& function) const
	{
		if (instruction.inputs.empty() || !instruction.output)
		{
			return !m_done;
		}
		auto readResult{ ReadValue(frame, function, instruction.inputs[0]) };
		if (!readResult)
		{
			return std::unexpected(readResult.error());
		}
		WriteValue(frame, *instruction.output, *readResult);
		return !m_done;
	}

	Simulator::StepResult Simulator::HandleBinaryOp(SimFrame& frame, const ir::Instr& instruction, const ir::Function& function) const
	{
		static constexpr std::size_t BinaryInputCount{ 2 };
		if (instruction.inputs.size() < BinaryInputCount || !instruction.output)
		{
			return !m_done;
		}

		auto leftResult{ ReadValue(frame, function, instruction.inputs[0]) };
		auto rightResult{ ReadValue(frame, function, instruction.inputs[1]) };
		if (!leftResult)
		{
			return std::unexpected(leftResult.error());
		}
		if (!rightResult)
		{
			return std::unexpected(rightResult.error());
		}
		if (IsDivisionByZero(instruction.op, *rightResult))
		{
			return std::unexpected(SimError::DivisionByZero);
		}

		WriteValue(frame, *instruction.output, ApplyBinaryOp(instruction.op, *leftResult, *rightResult));
		return !m_done;
	}

	Simulator::StepResult Simulator::HandleUnaryOp(SimFrame& frame, const ir::Instr& instruction, const ir::Function& function) const
	{
		if (instruction.inputs.empty() || !instruction.output)
		{
			return !m_done;
		}

		auto operandResult{ ReadValue(frame, function, instruction.inputs[0]) };
		if (!operandResult)
		{
			return std::unexpected(operandResult.error());
		}

		RegValue unaryResult{};
		if (instruction.op == ir::Op::Neg)
		{
			unaryResult = std::visit(
			    Overloaded{
			        [](int64_t value) noexcept -> RegValue {
				        return static_cast<int64_t>(0U - static_cast<uint64_t>(value));
			        },
			        [](uint64_t value) noexcept -> RegValue {
				        return static_cast<uint64_t>(-static_cast<int64_t>(value));
			        },
			        [](double value) noexcept -> RegValue { return -value; },
			        [](bool value) noexcept -> RegValue { return !value; },
			    },
			    *operandResult);
		}
		else // ir::Op::Not
		{
			unaryResult = std::visit(
			    Overloaded{
			        [](int64_t value) noexcept -> RegValue { return ~value; },
			        [](uint64_t value) noexcept -> RegValue { return ~value; },
			        [](double) noexcept -> RegValue { return double{ 0 }; },
			        [](bool value) noexcept -> RegValue { return !value; },
			    },
			    *operandResult);
		}
		WriteValue(frame, *instruction.output, unaryResult);
		return !m_done;
	}

	Simulator::StepResult Simulator::HandleCmpOp(SimFrame& frame, const ir::Instr& instruction, const ir::Function& function) const
	{
		static constexpr std::size_t BinaryInputCount{ 2 };
		if (instruction.inputs.size() < BinaryInputCount || !instruction.output || !instruction.cmpKind)
		{
			return !m_done;
		}

		auto leftResult{ ReadValue(frame, function, instruction.inputs[0]) };
		auto rightResult{ ReadValue(frame, function, instruction.inputs[1]) };
		if (!leftResult)
		{
			return std::unexpected(leftResult.error());
		}
		if (!rightResult)
		{
			return std::unexpected(rightResult.error());
		}

		WriteValue(frame, *instruction.output, ApplyComparison(*instruction.cmpKind, *leftResult, *rightResult));
		return !m_done;
	}

	Simulator::StepResult Simulator::HandleJumpOp(SimFrame& frame, const ir::Instr& instruction) const
	{
		if (!instruction.trueTarget)
		{
			return !m_done;
		}
		frame.block = *instruction.trueTarget;
		frame.pc = 0;
		return !m_done;
	}

	Simulator::StepResult Simulator::HandleBranchOp(SimFrame& frame, const ir::Instr& instruction, const ir::Function& function) const
	{
		if (instruction.inputs.empty())
		{
			return !m_done;
		}

		auto conditionResult{ ReadValue(frame, function, instruction.inputs[0]) };
		if (!conditionResult)
		{
			return std::unexpected(conditionResult.error());
		}

		const bool taken{ std::visit(
			Overloaded{
			    [](int64_t value) noexcept -> bool { return value != int64_t{ 0 }; },
			    [](uint64_t value) noexcept -> bool { return value != uint64_t{ 0 }; },
			    [](double value) noexcept -> bool { return value != 0.0; },
			    [](bool value) noexcept -> bool { return value; },
			},
			*conditionResult) };

		if (taken && instruction.trueTarget)
		{
			frame.block = *instruction.trueTarget;
			frame.pc = 0;
		}
		else if (!taken && instruction.falseTarget)
		{
			frame.block = *instruction.falseTarget;
			frame.pc = 0;
		}
		return !m_done;
	}

	Simulator::StepResult Simulator::HandleCallOp(SimFrame& frame, const ir::Instr& instruction)
	{
		// A call into this function: registers, stack and memory stay shared.
		if (!instruction.callee && instruction.trueTarget && instruction.falseTarget)
		{
			if (frame.returns.size() == MaxLocalCallDepth)
			{
				return std::unexpected(SimError::StackOverflow);
			}
			frame.returns.push_back(*instruction.falseTarget);
			frame.block = *instruction.trueTarget;
			frame.pc = 0;
			return !m_done;
		}

		if (!instruction.callee)
		{
			return !m_done;
		}

		const FunctionCache* calleeCache{ FindFunctionCache(*instruction.callee) };
		if ((calleeCache == nullptr) || (calleeCache->function == nullptr))
		{
			return std::unexpected(SimError::UnknownFunction);
		}
		const ir::Function& calleeFunction{ *calleeCache->function };

		SimFrame calleeFrame{};
		calleeFrame.functionName = calleeFunction.name;
		calleeFrame.values.resize(calleeFunction.values.size());
		calleeFrame.block = (calleeFunction.EntryBlock() != nullptr) ? calleeFunction.EntryBlock()->id : BlockId{ 0 };
		calleeFrame.pc = 0;
		m_state.callStack.push_back(std::move(calleeFrame));
		return !m_done;
	}

	Simulator::StepResult Simulator::HandleRetOp(SimFrame& frame, const ir::Instr& instruction, const ir::Function& function)
	{
		if (!frame.returns.empty())
		{
			frame.block = frame.returns.back();
			frame.returns.pop_back();
			frame.pc = 0;
			return !m_done;
		}

		if (!instruction.inputs.empty())
		{
			auto returnResult{ ReadValue(frame, function, instruction.inputs[0]) };
			if (!returnResult)
			{
				return std::unexpected(returnResult.error());
			}
			m_returns.push_back(*returnResult);
		}
		m_state.callStack.pop_back();
		if (m_state.callStack.empty())
		{
			m_done = true;
		}
		return !m_done;
	}

} // namespace asmstudio
