#pragma once

#include <asmstudio/ir/Module.h>
#include <asmstudio/sim/SimState.h>
#include <cstdint>
#include <expected>

#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace asmstudio
{

	enum class SimError : std::uint8_t
	{
		DivisionByZero,
		UnknownFunction,
		StackOverflow,
		TypeMismatch,
		UnreachableInstruction,
		MaxStepsExceeded,
	};

	[[nodiscard]] constexpr std::string_view SimErrorName(SimError e) noexcept
	{
		switch (e)
		{
		case SimError::DivisionByZero: return "division by zero";
		case SimError::UnknownFunction: return "unknown function";
		case SimError::StackOverflow: return "stack overflow";
		case SimError::TypeMismatch: return "type mismatch";
		case SimError::UnreachableInstruction: return "unreachable instruction";
		case SimError::MaxStepsExceeded: return "max steps exceeded";
		}
		return "unknown error";
	}

	// The position before one executed instruction.
	struct TraceStep
	{
		std::size_t step{};
		std::string function;
		BlockId block{};
		std::size_t pc{};
	};

	class Simulator
	{
	public:
		static constexpr std::size_t KDefaultMaxSteps{ 100'000 };
		// Step() and Rewind() keep this many snapshots.
		static constexpr std::size_t KMaxSnapshots{ 1'000 };
		static constexpr std::size_t KDefaultMaxCallDepth{ 64 };

		explicit Simulator(const ir::Module& module, std::size_t maxSteps = KDefaultMaxSteps, std::size_t maxCallDepth = KDefaultMaxCallDepth);

		[[nodiscard]] std::expected<std::optional<RegValue>, SimError> Run(std::string_view functionName);

		[[nodiscard]] std::expected<bool, SimError> Step();

		void Rewind(std::size_t steps = 1);
		[[nodiscard]] std::vector<TraceStep> Trace() const;
		void Reset();

		[[nodiscard]] const SimState& State() const noexcept
		{
			return m_state;
		}
		[[nodiscard]] std::size_t StepCount() const noexcept
		{
			return m_stepCount;
		}
		[[nodiscard]] bool Done() const noexcept
		{
			return m_done;
		}

	private:
		struct FunctionCache
		{
			const ir::Function* function{ nullptr };
			std::unordered_map<BlockId, std::size_t, ir::BlockIdHash> blockIndexById;
		};

		using StepResult = std::expected<bool, SimError>;
		using ValueResult = std::expected<RegValue, SimError>;

		void Snapshot();
		[[nodiscard]] StepResult StepOne();

		[[nodiscard]] StepResult HandleConstOp(SimFrame& frame, const ir::Instr& instr) const;
		[[nodiscard]] StepResult HandleCopyOp(SimFrame& frame, const ir::Instr& instr, const ir::Function& function) const;
		[[nodiscard]] StepResult HandleBinaryOp(SimFrame& frame, const ir::Instr& instr, const ir::Function& function) const;
		[[nodiscard]] StepResult HandleUnaryOp(SimFrame& frame, const ir::Instr& instr, const ir::Function& function) const;
		[[nodiscard]] StepResult HandleCmpOp(SimFrame& frame, const ir::Instr& instr, const ir::Function& function) const;
		[[nodiscard]] StepResult HandleJumpOp(SimFrame& frame, const ir::Instr& instr) const;
		[[nodiscard]] StepResult HandleBranchOp(SimFrame& frame, const ir::Instr& instr, const ir::Function& function) const;
		[[nodiscard]] StepResult HandleCallOp(SimFrame& frame, const ir::Instr& instr);
		[[nodiscard]] StepResult HandleRetOp(SimFrame& frame, const ir::Instr& instr, const ir::Function& function);

		[[nodiscard]] static ValueResult ReadValue(const SimFrame& frame, const ir::Function& function, ValueId valueId);
		static void WriteValue(SimFrame& frame, ValueId id, RegValue newValue);

		[[nodiscard]] const FunctionCache* FindFunctionCache(std::string_view name) const noexcept;
		[[nodiscard]] static const ir::Block* FindBlock(const FunctionCache& cache, BlockId id) noexcept;

		const ir::Module& m_module;
		std::size_t m_maxSteps;
		std::size_t m_maxCallDepth;
		std::unordered_map<std::string_view, FunctionCache> m_functionCache;
		SimState m_state{};
		std::deque<SimState> m_history;  // snapshots for time-travel
		std::vector<RegValue> m_returns; // return values per call
		std::vector<TraceStep> m_steps;  // every step of the last Run()
		bool m_done{ true };
		std::size_t m_stepCount{ 0 };
	};
} // namespace asmstudio
