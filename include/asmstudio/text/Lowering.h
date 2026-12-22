#pragma once

#include <asmstudio/ir/Module.h>
#include <asmstudio/support/Diagnostic.h>

#include <expected>
#include <string_view>

namespace asmstudio::text
{
	// Translates assembly text into a module with one function, "main".
	// Registers r0-r15 start at zero; a bare `ret` returns r0.
	[[nodiscard]] std::expected<ir::Module, DiagnosticBag> Lower(std::string_view source);
} // namespace asmstudio::text
