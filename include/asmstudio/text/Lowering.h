#pragma once

#include <asmstudio/ir/Module.h>
#include <asmstudio/support/Diagnostic.h>

#include <expected>
#include <string_view>

namespace asmstudio::text
{
	/**
	 * @brief Translates assembly text into a module with one function, "main". Registers start at zero and a bare `ret` returns r0.
	 *
	 * @param source Assembly text.
	 * @return The module, or every problem found. Parser warnings are errors here.
	 */
	[[nodiscard]] std::expected<ir::Module, DiagnosticBag> Lower(std::string_view source);
} // namespace asmstudio::text
