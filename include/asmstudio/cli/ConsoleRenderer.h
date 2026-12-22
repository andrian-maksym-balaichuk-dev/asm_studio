#pragma once

#include <asmstudio/engine/Session.h>

#include <iosfwd>

namespace asmstudio::cli
{
	/**
	 * @brief Prints the returned value, after the steps if asked.
	 *
	 * @param out Destination.
	 * @param result Run outcome.
	 * @param withTrace Print every step first.
	 */
	void RenderRun(std::ostream& out, const engine::RunResult& result, bool withTrace);
	/**
	 * @brief Prints one line per diagnostic.
	 *
	 * @param out Destination.
	 * @param diagnostics Problems to print.
	 */
	void RenderDiagnostics(std::ostream& out, const DiagnosticBag& diagnostics);
	/**
	 * @brief Prints the command line help.
	 *
	 * @param out Destination.
	 */
	void RenderUsage(std::ostream& out);
} // namespace asmstudio::cli
