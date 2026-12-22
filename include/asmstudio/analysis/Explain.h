#pragma once

#include <asmstudio/ir/Module.h>

#include <string>

namespace asmstudio
{
	/**
	 * @brief Summarizes a function in words.
	 *
	 * @param function Function to describe.
	 * @return The summary.
	 */
	[[nodiscard]] std::string Explain(const ir::Function& function);
	/**
	 * @brief Summarizes every function in words.
	 *
	 * @param module Module to describe.
	 * @return The summary.
	 */
	[[nodiscard]] std::string Explain(const ir::Module& module);
} // namespace asmstudio
