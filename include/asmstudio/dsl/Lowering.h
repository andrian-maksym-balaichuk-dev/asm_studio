#pragma once

#include <asmstudio/ir/Module.h>
#include <asmstudio/support/Diagnostic.h>

#include <memory>
#include <span>
#include <string_view>

namespace asmstudio
{
	class Function;

	// Translates a collection of API-level Function objects into an ir::Module, performing lowering and emitting
	// diagnostics as needed. Program::Build() calls this once every function is defined.
	[[nodiscard]] ir::Module
	Lower(std::string_view moduleName, std::span<const std::unique_ptr<Function>> functions, DiagnosticBag& diagnostics);
} // namespace asmstudio
