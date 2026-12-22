#pragma once

#include <asmstudio/support/SourceLocation.h>

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace asmstudio
{
	/**
	 * @brief How serious a diagnostic is; Error and Fatal fail a build or parse.
	 */
	enum class Severity : std::uint8_t
	{
		Note,
		Warning,
		Error,
		Fatal,
	};

	/**
	 * @brief One message about the input. A range with line 0 has no location.
	 */
	struct Diagnostic
	{
		Severity severity;
		std::string message;
		SourceRange range;
	};

	/**
	 * @brief Collects diagnostics in the order they are emitted.
	 */
	class DiagnosticBag
	{
	public:
		/**
		 * @brief Appends a diagnostic.
		 *
		 * @param severity How serious the problem is.
		 * @param message Text shown to the user.
		 * @param range Source position, or empty when there is none.
		 */
		void Emit(Severity severity, std::string message, SourceRange range = {});

		/**
		 * @brief Checks for a failure.
		 *
		 * @return True if any diagnostic is an Error or Fatal.
		 */
		[[nodiscard]] bool HasErrors() const noexcept;
		/**
		 * @brief Checks whether nothing was emitted.
		 *
		 * @return True if there are no diagnostics.
		 */
		[[nodiscard]] bool Empty() const noexcept;
		/**
		 * @brief Gives the diagnostics in emission order.
		 *
		 * @return A view that the next Emit() or Clear() invalidates.
		 */
		[[nodiscard]] std::span<const Diagnostic> All() const noexcept;

		/**
		 * @brief Formats one "severity[:line:col]: message" line per diagnostic.
		 *
		 * @return The lines, each ending in a newline.
		 */
		[[nodiscard]] std::string ToString() const;
		/**
		 * @brief Removes every diagnostic.
		 */
		void Clear() noexcept;

	private:
		std::vector<Diagnostic> m_diagnostics;
	};
} // namespace asmstudio
