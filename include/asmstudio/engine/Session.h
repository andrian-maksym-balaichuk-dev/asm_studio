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
	constexpr std::size_t MaxSourceBytes{ std::size_t{ 64 } * 1024 };

	enum class Target : std::uint8_t
	{
		Pseudo,
		Arm64,
	};

	struct RunResult
	{
		std::optional<RegValue> value;
		std::vector<TraceStep> trace;
	};

	// One loaded program and everything a user interface can ask about it.
	class Session
	{
	public:
		explicit Session(ir::Module module);

		[[nodiscard]] static std::expected<Session, DiagnosticBag> FromText(std::string_view source);

		OptimizeReport Optimize(OptimizationLevel level);

		[[nodiscard]] const ir::Module& Module() const noexcept;
		[[nodiscard]] std::string IrText() const;
		[[nodiscard]] std::string Assembly(Target target) const;
		[[nodiscard]] std::string CfgDot() const;
		[[nodiscard]] std::string Explain() const;
		[[nodiscard]] std::expected<RunResult, SimError> Run(std::string_view function) const;

	private:
		ir::Module m_module;
	};

	// "42", "true", "2.5" or "void".
	[[nodiscard]] std::string ValueText(const std::optional<RegValue>& value);
} // namespace asmstudio::engine
