#include <asmstudio/engine/Session.h>

#include <asmstudio/analysis/CfgDot.h>
#include <asmstudio/analysis/Explain.h>
#include <asmstudio/emit/Arm64Emitter.h>
#include <asmstudio/emit/PseudoEmitter.h>
#include <asmstudio/text/Lowering.h>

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
		return text::Lower(source).transform([](ir::Module module) { return Session{ std::move(module) }; });
	}

	OptimizeReport Session::Optimize(const OptimizationLevel level)
	{
		return asmstudio::Optimize(m_module, level);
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
		return (target == Target::Arm64) ? EmitArm64AsmVolatile(m_module) : EmitPseudoAsm(m_module);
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
		return simulator.Run(function).transform([&simulator](const std::optional<RegValue> value) {
			return RunResult{ .value = value, .trace = simulator.Trace() };
		});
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
