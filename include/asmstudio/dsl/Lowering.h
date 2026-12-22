#pragma once

#include <asmstudio/ir/Module.h>
#include <asmstudio/support/Diagnostic.h>
#include <span>

#include <memory>
#include <string_view>

namespace asmstudio
{
	class Function;

	// Translates a collection of API-level Function objects into an ir::Module, performing lowering and emitting diagnostics as needed.
	// This is the main entry point for the lowering phase, called by Program::build() after the user has finished defining their functions.
	[[nodiscard]] ir::Module
	Lower(std::string_view moduleName, std::span<const std::unique_ptr<Function>> functions, DiagnosticBag& diagnostics);
} // namespace asmstudio
