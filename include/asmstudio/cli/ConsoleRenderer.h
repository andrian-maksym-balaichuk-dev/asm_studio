#pragma once

#include <asmstudio/engine/Session.h>

#include <iosfwd>

namespace asmstudio::cli
{
	// Turns engine results into terminal text.
	void RenderRun(std::ostream& out, const engine::RunResult& result, bool withTrace);
	void RenderDiagnostics(std::ostream& out, const DiagnosticBag& diagnostics);
	void RenderUsage(std::ostream& out);
} // namespace asmstudio::cli
