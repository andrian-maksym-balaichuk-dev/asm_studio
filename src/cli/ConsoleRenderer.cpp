#include <asmstudio/cli/ConsoleRenderer.h>

#include <format>
#include <ostream>

namespace asmstudio::cli
{
	void RenderRun(std::ostream& out, const engine::RunResult& result, const bool withTrace)
	{
		if (withTrace)
		{
			for (const TraceStep& step : result.trace)
			{
				out << std::format("step {:>4}  fn={} block={} pc={}\n", step.step, step.function, step.block.value,
				                   step.pc);
			}
		}
		out << engine::ValueText(result.value) << '\n';
	}

	void RenderDiagnostics(std::ostream& out, const DiagnosticBag& diagnostics)
	{
		out << diagnostics.ToString();
	}

	void RenderUsage(std::ostream& out)
	{
		out << "usage: asmstudio <run|ir|asm|cfg|explain> <file|-> [options]\n"
		       "  --opt none|basic|aggressive  optimize first (default: none)\n"
		       "  --target pseudo|arm64        output of `asm` (default: pseudo)\n"
		       "  --function NAME              function to `run` (default: main)\n"
		       "  --trace                      print every step of `run`\n";
	}
} // namespace asmstudio::cli
