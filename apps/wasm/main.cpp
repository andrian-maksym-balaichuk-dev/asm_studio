// Browser bindings: one call returns every view of a program as a plain object.
#include <asmstudio/engine/Session.h>

#include <emscripten/bind.h>
#include <emscripten/val.h>

#include <algorithm>
#include <string>

namespace
{
	using asmstudio::OptimizationLevel;
	using emscripten::val;

	constexpr std::size_t MaxShownSteps{ 500 };

	val Compile(const std::string& source, const int level)
	{
		val result{ val::object() };
		auto session{ asmstudio::engine::Session::FromText(source) };
		if (!session)
		{
			result.set("error", session.error().ToString());
			return result;
		}
		const auto report{ session->Optimize(static_cast<OptimizationLevel>(std::clamp(level, 0, 2))) };

		std::string passes{};
		for (const auto& pass : report.firedPasses) { passes += (passes.empty() ? "" : ", ") + pass; }
		result.set("passes", passes);

		std::size_t instructions{};
		for (const auto& function : session->Module().functions)
		{
			for (const auto& block : function.blocks) { instructions += block.instrs.size(); }
		}
		result.set("instructions", instructions);

		result.set("ir", session->IrText());
		result.set("pseudo", session->Assembly(asmstudio::engine::Target::Pseudo));
		result.set("arm64", session->Assembly(asmstudio::engine::Target::Arm64));
		result.set("cfg", session->CfgDot());
		result.set("explain", session->Explain());

		std::string run{};
		if (const auto outcome{ session->Run("main") })
		{
			result.set("value", asmstudio::engine::ValueText(outcome->value));
			result.set("steps", outcome->trace.size());
			run = "result: " + asmstudio::engine::ValueText(outcome->value) +
			    "\nsteps: " + std::to_string(outcome->trace.size()) + "\n\n";
			const std::size_t shown{ std::min(outcome->trace.size(), MaxShownSteps) };
			for (std::size_t i{ 0 }; i < shown; ++i)
			{
				const auto& step{ outcome->trace[i] };
				run += std::to_string(step.step) + "  block " + std::to_string(step.block.value) + "  pc " +
				    std::to_string(step.pc) + '\n';
			}
			if (shown < outcome->trace.size())
			{
				run += "...\n";
			}
		}
		else
		{
			run = "error: " + std::string{ asmstudio::SimErrorName(outcome.error()) };
		}
		result.set("run", run);
		return result;
	}
} // namespace

EMSCRIPTEN_BINDINGS(asmstudio)
{
	emscripten::function("compile", &Compile);
}
