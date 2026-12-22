#pragma once

#include <asmstudio/ir/Module.h>
#include <asmstudio/sim/SimState.h>

#include <cstdint>
#include <deque>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace asmstudio
{

	/**
	 * @brief Why a simulation stopped.
	 */
	enum class SimError : std::uint8_t
	{
		DivisionByZero,
		UnknownFunction,
		StackOverflow,
		TypeMismatch,
		UnreachableInstruction,
		MaxStepsExceeded,
		StackUnderflow,
		BadAddress,
	};

	/**
	 * @brief Gives a readable message.
	 *
	 * @param e Error to describe.
	 * @return The message.
	 */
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
		case SimError::StackUnderflow: return "pop from an empty stack";
		case SimError::BadAddress: return "address out of bounds";
		}
		return "unknown error";
	}

	/**
	 * @brief The position before one executed instruction.
	 */
	struct TraceStep
	{
		std::size_t step{};
		std::string function;
		BlockId block{};
		std::size_t pc{};
	};

	/**
	 * @brief Interprets IR one instruction at a time.
	 */
	class Simulator
	{
	public:
		static constexpr std::size_t DefaultMaxSteps{ 100'000 };
		static constexpr std::size_t MaxSnapshots{ 1'000 }; /**< Snapshots Step() and Rewind() keep. */
		static constexpr std::size_t DefaultMaxCallDepth{ 64 };
		static constexpr std::size_t MaxLocalCallDepth{ 1'024 };
		static constexpr std::size_t MaxStackValues{ 1'024 };
		static constexpr std::size_t MemoryWords{ 1'024 }; /**< valid addresses are 0 to MemoryWords - 1 */

		/**
		 * @brief Prepares a module for running.
		 *
		 * @param module Must outlive the simulator and stay unchanged.
		 * @param maxSteps Run() fails past this many instructions.
		 * @param maxCallDepth Calls nested deeper than this overflow.
		 */
		explicit Simulator(const ir::Module& module, std::size_t maxSteps = DefaultMaxSteps, std::size_t maxCallDepth = DefaultMaxCallDepth);

		/**
		 * @brief Turns off the snapshots Rewind() needs, which cost a copy of the state per instruction.
		 */
		void DisableHistory() noexcept
		{
			m_keepHistory = false;
		}

		/**
		 * @brief Resets, then runs a function to its end.
		 *
		 * @param functionName Function to run.
		 * @return The last value returned, empty for a void run, or the error.
		 */
		[[nodiscard]] std::expected<std::optional<RegValue>, SimError> Run(std::string_view functionName);

		/**
		 * @brief Resets and enters a function without running it; Step() then executes it.
		 *
		 * @param functionName Function to enter.
		 * @return Nothing, or UnknownFunction.
		 */
		[[nodiscard]] std::expected<void, SimError> Start(std::string_view functionName);

		/**
		 * @brief Gives the instruction Step() would execute.
		 *
		 * @return The instruction, or nullptr when finished or past the end of a block.
		 */
		[[nodiscard]] const ir::Instr* NextInstruction() const noexcept;

		/**
		 * @brief Gives the value of the last return executed.
		 *
		 * @return The value, or empty before any value was returned.
		 */
		[[nodiscard]] std::optional<RegValue> Result() const noexcept
		{
			return m_returns.empty() ? std::optional<RegValue>{} : std::optional<RegValue>{ m_returns.back() };
		}

		/**
		 * @brief Executes one instruction of an unfinished run. After Run() there is nothing to do until Rewind().
		 *
		 * @return True while more instructions remain, or the error.
		 */
		[[nodiscard]] std::expected<bool, SimError> Step();

		/**
		 * @brief Goes back to an earlier snapshot; only the last MaxSnapshots are kept.
		 *
		 * @param steps Snapshots to drop.
		 */
		void Rewind(std::size_t steps = 1);
		/**
		 * @brief Gives every position of the last Run().
		 *
		 * @return The steps in execution order.
		 */
		[[nodiscard]] std::vector<TraceStep> Trace() const;
		/**
		 * @brief Discards the state, history and trace.
		 */
		void Reset();

		/**
		 * @brief Gives the current call stack.
		 *
		 * @return A reference that Run(), Step() and Rewind() change.
		 */
		[[nodiscard]] const SimState& State() const noexcept
		{
			return m_state;
		}
		/**
		 * @brief Counts the instructions executed by the last Run(); Step() does not add to it.
		 *
		 * @return The count.
		 */
		[[nodiscard]] std::size_t StepCount() const noexcept
		{
			return m_stepCount;
		}
		/**
		 * @brief Checks whether execution finished.
		 *
		 * @return True before the first Run() and after the last instruction.
		 */
		[[nodiscard]] bool Done() const noexcept
		{
			return m_done;
		}

	private:
		/**
		 * @brief Block lookup table of one function.
		 */
		struct FunctionCache
		{
			const ir::Function* function{ nullptr };
			std::unordered_map<BlockId, std::size_t, ir::BlockIdHash> blockIndexById;
		};

		using StepResult = std::expected<bool, SimError>;      /**< Whether more instructions remain, or the error. */
		using ValueResult = std::expected<RegValue, SimError>; /**< A value read, or why it could not be. */

		/**
		 * @brief Saves the state for Rewind(), dropping the oldest when full.
		 */
		void Snapshot();
		/**
		 * @brief Executes the next instruction.
		 *
		 * @return True while more remain, or the error.
		 */
		[[nodiscard]] StepResult StepOne();

		/**
		 * @brief Executes Const.
		 *
		 * @param frame Frame of the running function.
		 * @param instr Instruction to execute.
		 * @return True while more remain, or the error.
		 */
		[[nodiscard]] StepResult HandleConstOp(SimFrame& frame, const ir::Instr& instr) const;
		/**
		 * @brief Executes Copy.
		 *
		 * @param frame Frame of the running function.
		 * @param instr Instruction to execute.
		 * @param function Function being run.
		 * @return True while more remain, or the error.
		 */
		[[nodiscard]] StepResult HandleCopyOp(SimFrame& frame, const ir::Instr& instr, const ir::Function& function) const;
		/**
		 * @brief Executes a binary operation.
		 *
		 * @param frame Frame of the running function.
		 * @param instr Instruction to execute.
		 * @param function Function being run.
		 * @return True while more remain, or the error.
		 */
		[[nodiscard]] StepResult HandleBinaryOp(SimFrame& frame, const ir::Instr& instr, const ir::Function& function) const;
		/**
		 * @brief Executes Neg or Not.
		 *
		 * @param frame Frame of the running function.
		 * @param instr Instruction to execute.
		 * @param function Function being run.
		 * @return True while more remain, or the error.
		 */
		[[nodiscard]] StepResult HandleUnaryOp(SimFrame& frame, const ir::Instr& instr, const ir::Function& function) const;
		/**
		 * @brief Executes Cmp.
		 *
		 * @param frame Frame of the running function.
		 * @param instr Instruction to execute.
		 * @param function Function being run.
		 * @return True while more remain, or the error.
		 */
		[[nodiscard]] StepResult HandleCmpOp(SimFrame& frame, const ir::Instr& instr, const ir::Function& function) const;
		/**
		 * @brief Executes Jmp.
		 *
		 * @param frame Frame of the running function.
		 * @param instr Instruction to execute.
		 * @return True while more remain, or the error.
		 */
		[[nodiscard]] StepResult HandleJumpOp(SimFrame& frame, const ir::Instr& instr) const;
		/**
		 * @brief Executes BrTrue.
		 *
		 * @param frame Frame of the running function.
		 * @param instr Instruction to execute.
		 * @param function Function being run.
		 * @return True while more remain, or the error.
		 */
		[[nodiscard]] StepResult HandleBranchOp(SimFrame& frame, const ir::Instr& instr, const ir::Function& function) const;
		/**
		 * @brief Pushes a frame for the callee; arguments are not passed.
		 *
		 * @param frame Frame of the running function.
		 * @param instr Instruction to execute.
		 * @return True while more remain, or the error.
		 */
		[[nodiscard]] StepResult HandleCallOp(SimFrame& frame, const ir::Instr& instr);
		/**
		 * @brief Executes Push, Pop, Load or Store.
		 *
		 * @param frame Frame of the running function.
		 * @param instr Instruction to execute.
		 * @param function Function being run.
		 * @return True while more remain, or the error.
		 */
		[[nodiscard]] StepResult HandleMemoryOp(SimFrame& frame, const ir::Instr& instr, const ir::Function& function);
		/**
		 * @brief Pops the frame; this can invalidate frame.
		 *
		 * @param frame Frame of the running function.
		 * @param instr Instruction to execute.
		 * @param function Function being run.
		 * @return True while more remain, or the error.
		 */
		[[nodiscard]] StepResult HandleRetOp(SimFrame& frame, const ir::Instr& instr, const ir::Function& function);

		/**
		 * @brief Reads a value, falling back to its constant.
		 *
		 * @param frame Frame that holds written values.
		 * @param function Function that holds constants.
		 * @param valueId Value to read.
		 * @return The value, or TypeMismatch if it was never set.
		 */
		[[nodiscard]] static ValueResult ReadValue(const SimFrame& frame, const ir::Function& function, ValueId valueId);
		/**
		 * @brief Stores a value, growing the frame if needed.
		 *
		 * @param frame Frame to change.
		 * @param id Value to write.
		 * @param newValue Data to store.
		 */
		static void WriteValue(SimFrame& frame, ValueId id, RegValue newValue);

		/**
		 * @brief Looks up a function by name.
		 *
		 * @param name Function name.
		 * @return The cache, or nullptr.
		 */
		[[nodiscard]] const FunctionCache* FindFunctionCache(std::string_view name) const noexcept;
		/**
		 * @brief Looks up a block through the cache.
		 *
		 * @param cache Cache of the function.
		 * @param id Block id.
		 * @return The block, or nullptr.
		 */
		[[nodiscard]] static const ir::Block* FindBlock(const FunctionCache& cache, BlockId id) noexcept;

		const ir::Module& m_module;
		std::size_t m_maxSteps;
		std::size_t m_maxCallDepth;
		std::unordered_map<std::string_view, FunctionCache> m_functionCache;
		SimState m_state{};
		std::deque<SimState> m_history;  /**< snapshots for time-travel */
		std::vector<RegValue> m_returns; /**< return values per call */
		std::vector<TraceStep> m_steps;  /**< every step of the last Run() */
		bool m_done{ true };
		bool m_keepHistory{ true };
		std::size_t m_stepCount{ 0 };
	};
} // namespace asmstudio
