#pragma once

#include <asmstudio/ir/Module.h>
#include <asmstudio/support/Diagnostic.h>

#include <memory>
#include <span>
#include <string_view>

namespace asmstudio
{
	class Function;

	/**
	 * @brief Translates DSL functions into IR.
	 *
	 * @param moduleName Name of the module.
	 * @param functions Finished functions.
	 * @param diagnostics Receives problems with the input.
	 * @return The module.
	 * @throws std::logic_error If a statement assigns a variable of another function.
	 */
	[[nodiscard]] ir::Module
	Lower(std::string_view moduleName, std::span<const std::unique_ptr<Function>> functions, DiagnosticBag& diagnostics);
} // namespace asmstudio
