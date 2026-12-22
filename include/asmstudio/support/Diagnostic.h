#pragma once

#include <span>
#include <asmstudio/support/SourceLocation.h>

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
    void emit(Severity severity, std::string message, SourceRange range = {});

    [[nodiscard]] bool hasErrors() const noexcept;
    [[nodiscard]] bool empty() const noexcept;
    [[nodiscard]] std::span<const Diagnostic> all() const noexcept;

    // One "severity[:line:col]: message" line per diagnostic.
    [[nodiscard]] std::string toString() const;
    void clear() noexcept;

private:
    std::vector<Diagnostic> m_diagnostics;
};
} // namespace asmstudio
