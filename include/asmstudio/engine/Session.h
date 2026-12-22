#pragma once

#include <asmstudio/emit/NativeEmitter.h>
#include <asmstudio/ir/Module.h>
#include <asmstudio/opt/Optimizer.h>
#include <asmstudio/sim/Simulator.h>
#include <asmstudio/support/Diagnostic.h>

#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace asmstudio::engine
{
	/**
	 * @brief Largest source text FromText() accepts.
	 */
	constexpr std::size_t MaxSourceBytes{ std::size_t{ 64 } * 1024 };

	/**
	 * @brief Kind of listing Assembly() writes.
	 */
	enum class Target : std::uint8_t
	{
		Pseudo,
		Arm64,
		X64,
	};

	/**
	 * @brief Outcome of a successful run.
	 */
	struct RunResult
	{
		std::optional<RegValue> value;
		std::vector<TraceStep> trace;
	};

	/**
	 * @brief One loaded program and everything a user interface can ask about it.
	 */
	/**
	 * @brief Instructions Session::Debug() records before it gives up.
	 */
	constexpr std::size_t MaxDebugInstructions{ 20'000 };

	/**
	 * @brief The program after one more pass changed it.
	 */
	struct Stage
	{
		std::string pass; /**< empty for the program as loaded */
		std::string ir;
		std::size_t instructions{};
		std::optional<std::size_t> steps; /**< empty when the run fails */
	};

	/**
	 * @brief A register that an executed line wrote.
	 */
	struct RegisterWrite
	{
		std::size_t index{}; /**< into DebugTrace::registers */
		std::string value;
	};

	/**
	 * @brief One executed source line.
	 */
	struct DebugStep
	{
		std::uint32_t line{};
		BlockId block{};
		std::vector<RegisterWrite> writes;
		std::vector<RegisterWrite> memory;             /**< index is the address */
		std::optional<std::vector<std::string>> stack; /**< the whole stack, when the line changed it */
	};

	/**
	 * @brief A whole run, line by line. Registers start at 0.
	 */
	struct DebugTrace
	{
		std::vector<std::string> registers; /**< names of the values the program uses */
		std::vector<DebugStep> steps;
		std::optional<std::string> result; /**< set when the program returned */
		std::optional<std::string> error;  /**< why it stopped; the last step is the failing line */
	};

	class Session
	{
	public:
		/**
		 * @brief Takes ownership of a module.
		 *
		 * @param module Program to work on.
		 */
		explicit Session(ir::Module module);

		/**
		 * @brief Loads assembly text.
		 *
		 * @param source At most MaxSourceBytes of text.
		 * @return The session, or what is wrong with the text.
		 */
		[[nodiscard]] static std::expected<Session, DiagnosticBag> FromText(std::string_view source);

		/**
		 * @brief Optimizes the module in place; levels add up across calls.
		 *
		 * @param level Level to apply.
		 * @return What changed.
		 */
		OptimizeReport Optimize(OptimizationLevel level);

		/**
		 * @brief Gives the loaded module.
		 *
		 * @return A reference valid while the session lives.
		 */
		[[nodiscard]] const ir::Module& Module() const noexcept;
		/**
		 * @brief Lists the IR.
		 *
		 * @return The listing.
		 */
		[[nodiscard]] std::string IrText() const;
		/**
		 * @brief Lists the program as assembly.
		 *
		 * @param target Pseudo or ARM64.
		 * @return The listing.
		 */
		[[nodiscard]] std::string Assembly(Target target) const;
		/**
		 * @brief Draws the control flow.
		 *
		 * @return Graphviz DOT text.
		 */
		[[nodiscard]] std::string CfgDot() const;
		/**
		 * @brief Summarizes the program in words.
		 *
		 * @return The summary.
		 */
		[[nodiscard]] std::string Explain() const;
		/**
		 * @brief Simulates a function from a clean state.
		 *
		 * @param function Function to run.
		 * @return Value and trace, or the error.
		 */
		[[nodiscard]] std::expected<RunResult, SimError> Run(std::string_view function) const;

		/**
		 * @brief Shows where native code keeps each value.
		 *
		 * @param arch Processor to target.
		 * @return One entry per value the program uses.
		 */
		[[nodiscard]] std::vector<Location> Registers(NativeArch arch) const;
		/**
		 * @brief Gives the assembly a C-like program was compiled to.
		 *
		 * @return The assembly, or empty when the source already was assembly.
		 */
		[[nodiscard]] const std::string& GeneratedAssembly() const noexcept;
		/**
		 * @brief Optimizes a copy of the program and keeps every intermediate state.
		 *
		 * @param level Passes to apply.
		 * @return The program as loaded, then one entry per change.
		 */
		[[nodiscard]] std::vector<Stage> Stages(OptimizationLevel level) const;
		/**
		 * @brief Counts the IR instructions of all functions.
		 *
		 * @return The count.
		 */
		[[nodiscard]] std::size_t InstructionCount() const noexcept;
		/**
		 * @brief Runs a function and records what each source line did, also when the run fails.
		 *
		 * @param function Function to run.
		 * @return The trace, cut off after MaxDebugInstructions.
		 */
		[[nodiscard]] DebugTrace Debug(std::string_view function) const;

	private:
		ir::Module m_module;
		std::string m_generated;
	};

	/**
	 * @brief Formats a run value.
	 *
	 * @param value Value, possibly empty.
	 * @return Text such as "42", "true", "2.5" or "void".
	 */
	[[nodiscard]] std::string ValueText(const std::optional<RegValue>& value);
} // namespace asmstudio::engine
