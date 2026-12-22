#pragma once

#include <asmstudio/ir/Module.h>

#include <string>

namespace asmstudio
{
	/**
	 * @brief Draws the control flow of a function.
	 *
	 * @param function Function to draw.
	 * @return Graphviz DOT text.
	 */
	[[nodiscard]] std::string ToDot(const ir::Function& function);
	/**
	 * @brief Draws the control flow of every function.
	 *
	 * @param module Module to draw.
	 * @return Graphviz DOT text.
	 */
	[[nodiscard]] std::string ToDot(const ir::Module& module);
} // namespace asmstudio
