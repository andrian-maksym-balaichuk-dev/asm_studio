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
			if (const auto diagnostics{ session.error().All() }; !diagnostics.empty())
			{
				result.set("errorLine", diagnostics.front().range.line);
			}
			return result;
		}
		const auto report{ session->Optimize(static_cast<OptimizationLevel>(std::clamp(level, 0, 2))) };

		std::string passes{};
		for (const auto& pass : report.firedPasses) { passes += (passes.empty() ? "" : ", ") + pass; }
		result.set("passes", passes);

		result.set("instructions", session->InstructionCount());

		result.set("generated", session->GeneratedAssembly());
		result.set("ir", session->IrText());
		result.set("pseudo", session->Assembly(asmstudio::engine::Target::Pseudo));
		result.set("arm64", session->Assembly(asmstudio::engine::Target::Arm64));
		result.set("x86", session->Assembly(asmstudio::engine::Target::X64));
		auto locations{ val::array() };
		for (const auto& location : session->Registers(asmstudio::NativeArch::Arm64))
		{
			auto entry{ val::object() };
			entry.set("name", location.name);
			entry.set("place", location.place);
			entry.set("conflicts", location.conflicts);
			locations.call<void>("push", entry);
		}
		result.set("registers", locations);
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

	// Runs the program as written: optimized code no longer maps to registers and lines.
	[[nodiscard]] val Debug(const std::string& source)
	{
		auto trace{ val::object() };
		const auto session{ asmstudio::engine::Session::FromText(source) };
		if (!session)
		{
			trace.set("error", session.error().ToString());
			return trace;
		}

		const auto recorded{ session->Debug("main") };
		auto registers{ val::array() };
		for (const auto& name : recorded.registers) { registers.call<void>("push", name); }
		auto steps{ val::array() };
		for (const auto& step : recorded.steps)
		{
			auto writes{ val::array() };
			for (const auto& write : step.writes)
			{
				auto entry{ val::object() };
				entry.set("index", write.index);
				entry.set("value", write.value);
				writes.call<void>("push", entry);
			}
			auto entry{ val::object() };
			entry.set("line", step.line);
			entry.set("block", step.block.value);
			entry.set("writes", writes);
			auto memory{ val::array() };
			for (const auto& write : step.memory)
			{
				auto word{ val::object() };
				word.set("index", write.index);
				word.set("value", write.value);
				memory.call<void>("push", word);
			}
			entry.set("memory", memory);
			if (step.stack)
			{
				auto stack{ val::array() };
				for (const auto& value : *step.stack) { stack.call<void>("push", value); }
				entry.set("stack", stack);
			}
			steps.call<void>("push", entry);
		}
		trace.set("registers", registers);
		trace.set("steps", steps);
		if (recorded.result)
		{
			trace.set("result", *recorded.result);
		}
		if (recorded.error)
		{
			trace.set("error", *recorded.error);
		}
		return trace;
	}

	[[nodiscard]] val Stages(const std::string& source, const int level)
	{
		auto stages{ val::array() };
		const auto session{ asmstudio::engine::Session::FromText(source) };
		if (!session)
		{
			return stages;
		}
		for (const auto& stage : session->Stages(static_cast<OptimizationLevel>(std::clamp(level, 0, 2))))
		{
			auto entry{ val::object() };
			entry.set("pass", stage.pass);
			entry.set("ir", stage.ir);
			entry.set("instructions", stage.instructions);
			if (stage.steps)
			{
				entry.set("steps", *stage.steps);
			}
			stages.call<void>("push", entry);
		}
		return stages;
	}
} // namespace

EMSCRIPTEN_BINDINGS(asmstudio)
{
	emscripten::function("compile", &Compile);
	emscripten::function("debug", &Debug);
	emscripten::function("stages", &Stages);
}
