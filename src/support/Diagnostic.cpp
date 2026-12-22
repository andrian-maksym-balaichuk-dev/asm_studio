#include <span>
#include <algorithm>
#include <asmstudio/support/Diagnostic.h>

#include <format>
#include <string_view>
#include <utility>

namespace asmstudio
{
namespace
{
constexpr std::string_view severityLabel(Severity severity) noexcept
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

void DiagnosticBag::emit(Severity severity, std::string message, SourceRange range)
{
    m_diagnostics.push_back({ severity, std::move(message), range });
}

bool DiagnosticBag::hasErrors() const noexcept
{
    return std::ranges::any_of(m_diagnostics, [](const Diagnostic& diagnostic) {
        return diagnostic.severity == Severity::Error || diagnostic.severity == Severity::Fatal;
    });
}

bool DiagnosticBag::empty() const noexcept
{
    return m_diagnostics.empty();
}

std::span<const Diagnostic> DiagnosticBag::all() const noexcept
{
    return m_diagnostics;
}

std::string DiagnosticBag::toString() const
{
    std::string text{};
    for (const auto& [severity, message, range] : m_diagnostics)
    {
        text += severityLabel(severity);
        if (range.line != 0)
        {
            text += std::format(":{}:{}", range.line, range.col);
        }
        text += std::format(": {}\n", message);
    }
    return text;
}

void DiagnosticBag::clear() noexcept
{
    m_diagnostics.clear();
}
} // namespace asmstudio
