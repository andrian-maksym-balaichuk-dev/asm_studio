#pragma once

#include <asmstudio/dsl/Function.h>
#include <asmstudio/ir/Module.h>
#include <asmstudio/support/Diagnostic.h>

#include <expected>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace asmstudio
{
// Builds functions through the C++ API and lowers them to IR. It has no output of its own.
class Program
{
public:
    explicit Program(std::string name);

    [[nodiscard]] std::string_view name() const noexcept;

    Function& createFunction(std::string name);
    [[nodiscard]] std::span<const std::unique_ptr<Function>> functions() const noexcept;

    [[nodiscard]] std::expected<ir::Module, DiagnosticBag> build() const;

private:
    std::string m_name;
    std::vector<std::unique_ptr<Function>> m_functions;
};
} // namespace asmstudio
