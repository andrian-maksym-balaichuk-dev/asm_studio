#pragma once

#include <asmstudio/support/SourceLocation.h>
#include <span>

#include <string>
#include <vector>

namespace asmstudio
{
	enum class Severity
	{
		Note,
		Warning,
		Error,
		Fatal,
	};

	struct Diagnostic
	{
		Severity severity;
		std::string message;
		SourceRange range;
	};

	class DiagnosticBag
	{
	public:
		void Emit(Severity severity, std::string message, SourceRange range = {});

		[[nodiscard]] bool HasErrors() const noexcept;
		[[nodiscard]] bool Empty() const noexcept;
		[[nodiscard]] std::span<const Diagnostic> All() const noexcept;

		// One "severity[:line:col]: message" line per diagnostic.
		[[nodiscard]] std::string ToString() const;
		void Clear() noexcept;

	private:
		std::vector<Diagnostic> m_diagnostics;
	};
} // namespace asmstudio
