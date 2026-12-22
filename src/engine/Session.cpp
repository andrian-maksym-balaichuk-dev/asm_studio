#include <asmstudio/engine/Session.h>

#include <asmstudio/analysis/CfgDot.h>
#include <asmstudio/analysis/Explain.h>
#include <asmstudio/emit/PseudoEmitter.h>
#include <asmstudio/lang/Compiler.h>
#include <asmstudio/text/Lowering.h>

#include <algorithm>
#include <format>
#include <utility>

namespace asmstudio::engine
{
	Session::Session(ir::Module module) : m_module{ std::move(module) } {}

	std::expected<Session, DiagnosticBag> Session::FromText(const std::string_view source)
	{
		if (source.size() > MaxSourceBytes)
		{
			DiagnosticBag diagnostics{};
			diagnostics.Emit(Severity::Error, "input is larger than 64 KiB");
			return std::unexpected(std::move(diagnostics));
		}
		if (!lang::IsProgram(source))
		{
			return text::Lower(source).transform([](ir::Module module) { return Session{ std::move(module) }; });
		}

		auto compiled{ lang::Compile(source) };
		if (!compiled)
		{
			return std::unexpected(std::move(compiled.error()));
		}
		// Errors, stepping and highlighting all speak of the source, not of the assembly in between.
		const auto sourceLine{ [&compiled](const std::uint32_t line) {
			return ((line == 0) || (line > compiled->lines.size())) ? 0U : compiled->lines[line - 1];
		} };
		auto lowered{ text::Lower(compiled->assembly) };
		if (!lowered)
		{
			DiagnosticBag diagnostics{};
			for (const Diagnostic& found : lowered.error().All())
			{
				diagnostics.Emit(found.severity, found.message, SourceRange{ .line = sourceLine(found.range.line), .col = 1 });
			}
			return std::unexpected(std::move(diagnostics));
		}
		for (auto& function : lowered->functions)
		{
			for (auto& block : function.blocks)
			{
				for (auto& instr : block.instrs) { instr.line = sourceLine(instr.line); }
			}
		}
		Session session{ std::move(*lowered) };
		session.m_generated = std::move(compiled->assembly);
		return session;
	}

	OptimizeReport Session::Optimize(const OptimizationLevel level)
	{
		return asmstudio::Optimize(m_module, level);
	}

	const std::string& Session::GeneratedAssembly() const noexcept
	{
		return m_generated;
	}

	const ir::Module& Session::Module() const noexcept
	{
		return m_module;
	}

	std::string Session::IrText() const
	{
		return ir::ToText(m_module);
	}

	std::string Session::Assembly(const Target target) const
	{
		if (target == Target::Pseudo)
		{
			return EmitPseudoAsm(m_module);
		}
		return EmitNative(m_module, (target == Target::Arm64) ? NativeArch::Arm64 : NativeArch::X64).assembly;
	}

	std::string Session::CfgDot() const
	{
		return ToDot(m_module);
	}

	std::string Session::Explain() const
	{
		return asmstudio::Explain(m_module);
	}

	std::expected<RunResult, SimError> Session::Run(const std::string_view function) const
	{
		Simulator simulator{ m_module };
		simulator.DisableHistory();
		return simulator.Run(function).transform([&simulator](const std::optional<RegValue> value) {
			return RunResult{ .value = value, .trace = simulator.Trace() };
		});
	}

	std::size_t Session::InstructionCount() const noexcept
	{
		std::size_t count{ 0 };
		for (const auto& function : m_module.functions)
		{
			for (const auto& block : function.blocks) { count += block.instrs.size(); }
		}
		return count;
	}

	std::vector<Location> Session::Registers(const NativeArch arch) const
	{
		return EmitNative(m_module, arch).locations;
	}

	std::vector<Stage> Session::Stages(const OptimizationLevel level) const
	{
		Session working{ m_module };
		std::vector<Stage> stages{};
		const auto keep{ [&working, &stages](const std::string_view pass) {
			std::string ir{ working.IrText() };
			// A pass can change bookkeeping only; that is no stage to show.
			if (!stages.empty() && (stages.back().ir == ir))
			{
				return;
			}
			const auto run{ working.Run("main") };
			stages.push_back(
			    { std::string{ pass }, std::move(ir), working.InstructionCount(),
			      run ? std::optional{ run->trace.size() } : std::nullopt });
		} };
		keep("");
		static_cast<void>(MakeOptimizer(level).Run(working.m_module, keep));
		return stages;
	}

	DebugTrace Session::Debug(const std::string_view function) const
	{
		DebugTrace trace{};
		const ir::Function* const found{ m_module.FindFunction(function) };
		Simulator simulator{ m_module };
		simulator.DisableHistory();
		if ((found == nullptr) || !simulator.Start(function))
		{
			trace.error = std::string{ SimErrorName(SimError::UnknownFunction) };
			return trace;
		}

		std::vector<std::optional<std::size_t>> registerOf(found->values.size());
		for (std::size_t id{ 0 }; id < found->values.size(); ++id)
		{
			const std::string& name{ found->values[id].name };
			const auto used{ [id](const ir::Instr& instruction) {
				return (instruction.output && (instruction.output->value == id)) ||
				    std::ranges::any_of(instruction.inputs, [id](const ValueId input) { return input.value == id; });
			} };
			if (!name.empty() && std::ranges::any_of(found->blocks, [&used](const ir::Block& block) {
				    return std::ranges::any_of(block.instrs, used);
			    }))
			{
				registerOf[id] = trace.registers.size();
				trace.registers.push_back(name);
			}
		}

		DebugStep step{};
		for (std::size_t executed{ 0 }; !simulator.Done(); ++executed)
		{
			if (executed == MaxDebugInstructions)
			{
				trace.error = std::string{ SimErrorName(SimError::MaxStepsExceeded) };
				return trace;
			}
			const ir::Instr* const instruction{ simulator.NextInstruction() };
			const BlockId block{ simulator.State().callStack.back().block };
			const auto running{ simulator.Step() };
			if (instruction != nullptr)
			{
				step.line = instruction->line;
				step.block = block;
			}
			if (!running)
			{
				trace.error = std::string{ SimErrorName(running.error()) };
				trace.steps.push_back(std::move(step));
				return trace;
			}
			if (instruction == nullptr)
			{
				continue;
			}

			if (const auto output{ instruction->output }; output && !simulator.State().callStack.empty())
			{
				if (const auto slot{ registerOf[output->value] })
				{
					const auto& values{ simulator.State().callStack.back().values };
					step.writes.push_back({ *slot, ValueText(values[output->value]) });
				}
			}
			const SimState& state{ simulator.State() };
			if (instruction->op == ir::Op::Store)
			{
				const auto& address{ found->values[instruction->inputs[0].value] };
				const auto& held{ state.callStack.back().values[instruction->inputs[0].value] };
				const RegValue at{ held ? *held : RegValue{ std::get<std::int64_t>(address.constant.value_or(std::int64_t{})) } };
				const auto word{ static_cast<std::size_t>(std::get<std::int64_t>(at)) };
				step.memory.push_back({ word, ValueText(state.memory[word]) });
			}
			if ((instruction->op == ir::Op::Push) || (instruction->op == ir::Op::Pop))
			{
				auto& stack{ step.stack.emplace() };
				for (const RegValue& value : state.stack) { stack.push_back(ValueText(value)); }
			}
			if (instruction->op == ir::Op::Ret)
			{
				if (simulator.Done() || simulator.State().callStack.empty())
				{
					trace.result = ValueText(simulator.Result());
				}
			}

			// A line ends where the next instruction belongs to another one; terminators always end it.
			const ir::Instr* const next{ simulator.NextInstruction() };
			const bool lineEnds{ instruction->IsTerminator() || (next == nullptr) || (next->line != instruction->line) };
			if (lineEnds && (instruction->line != 0))
			{
				trace.steps.push_back(std::move(step));
				step = {};
			}
		}
		return trace;
	}

	std::string ValueText(const std::optional<RegValue>& value)
	{
		if (!value)
		{
			return "void";
		}
		return std::visit([](const auto held) { return std::format("{}", held); }, *value);
	}
} // namespace asmstudio::engine
