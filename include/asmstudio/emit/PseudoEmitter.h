#pragma once

#include <asmstudio/ir/Module.h>

#include <string>

namespace asmstudio
{
	/**
	 * @brief Writes a readable listing; it is not meant to assemble.
	 *
	 * @param function Function to list.
	 * @return The listing.
	 */
	[[nodiscard]] std::string EmitPseudoAsm(const ir::Function& function);
	/**
	 * @brief Writes a readable listing of every function.
	 *
	 * @param module Module to list.
	 * @return The listing.
	 */
	[[nodiscard]] std::string EmitPseudoAsm(const ir::Module& module);
} // namespace asmstudio
