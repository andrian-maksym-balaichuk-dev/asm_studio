#include <algorithm>
#include <asmstudio/support/Diagnostic.h>
#include <span>

#include <format>
#include <string_view>
#include <utility>

namespace asmstudio
{
	namespace
	{
		constexpr std::string_view SeverityLabel(Severity severity) noexcept
		{
			switch (severity)
			{
			case Severity::Note: return "note";
			case Severity::Warning: return "warning";
			case Severity::Error: return "error";
			case Severity::Fatal: return "fatal";
			}
			return "unknown";
		}
	} // namespace

	void DiagnosticBag::Emit(Severity severity, std::string message, SourceRange range)
	{
		m_diagnostics.push_back({ severity, std::move(message), range });
	}

	bool DiagnosticBag::HasErrors() const noexcept
	{
		return std::ranges::any_of(m_diagnostics, [](const Diagnostic& diagnostic) {
			return diagnostic.severity == Severity::Error || diagnostic.severity == Severity::Fatal;
		});
	}

	bool DiagnosticBag::Empty() const noexcept
	{
		return m_diagnostics.empty();
	}

	std::span<const Diagnostic> DiagnosticBag::All() const noexcept
	{
		return m_diagnostics;
	}

	std::string DiagnosticBag::ToString() const
	{
		std::string text{};
		for (const auto& [severity, message, range] : m_diagnostics)
		{
			text += SeverityLabel(severity);
			if (range.line != 0)
			{
				text += std::format(":{}:{}", range.line, range.col);
			}
			text += std::format(": {}\n", message);
		}
		return text;
	}

	void DiagnosticBag::Clear() noexcept
	{
		m_diagnostics.clear();
	}
} // namespace asmstudio
