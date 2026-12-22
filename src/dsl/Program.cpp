#include <asmstudio/dsl/Program.h>

#include <asmstudio/dsl/Lowering.h>

#include <utility>

namespace asmstudio
{
	Program::Program(std::string name) : m_name{ std::move(name) } {}

	std::string_view Program::Name() const noexcept
	{
		return m_name;
	}

	Function& Program::CreateFunction(std::string name)
	{
		m_functions.push_back(std::make_unique<Function>(std::move(name)));
		return *m_functions.back();
	}

	std::span<const std::unique_ptr<Function>> Program::Functions() const noexcept
	{
		return m_functions;
	}

	std::expected<ir::Module, DiagnosticBag> Program::Build() const
	{
		DiagnosticBag diagnostics{};
		if (m_functions.empty())
		{
			diagnostics.Emit(Severity::Error, "Program '" + m_name + "' has no functions.");
			return std::unexpected(std::move(diagnostics));
		}

		ir::Module module{ Lower(m_name, m_functions, diagnostics) };
		if (diagnostics.HasErrors())
		{
			return std::unexpected(std::move(diagnostics));
		}
		return module;
	}
} // namespace asmstudio
