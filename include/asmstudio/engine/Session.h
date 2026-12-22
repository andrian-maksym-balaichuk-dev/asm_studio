#pragma once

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

	private:
		ir::Module m_module;
	};

	/**
	 * @brief Formats a run value.
	 *
	 * @param value Value, possibly empty.
	 * @return Text such as "42", "true", "2.5" or "void".
	 */
	[[nodiscard]] std::string ValueText(const std::optional<RegValue>& value);
} // namespace asmstudio::engine
