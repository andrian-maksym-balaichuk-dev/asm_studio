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
	/**
	 * @brief Builds functions through the C++ API and lowers them to IR. It has no output of its own.
	 */
	class Program
	{
	public:
		/**
		 * @brief Creates an empty program.
		 *
		 * @param name Module name.
		 */
		explicit Program(std::string name);

		/**
		 * @brief Gives the program name.
		 *
		 * @return A view valid while the program lives.
		 */
		[[nodiscard]] std::string_view Name() const noexcept;

		/**
		 * @brief Adds a function.
		 *
		 * @param name Function name.
		 * @return A reference that stays valid while the program lives.
		 */
		Function& CreateFunction(std::string name);
		/**
		 * @brief Gives the functions in creation order.
		 *
		 * @return A view that CreateFunction() invalidates.
		 */
		[[nodiscard]] std::span<const std::unique_ptr<Function>> Functions() const noexcept;

		/**
		 * @brief Lowers the program to IR; it can be called again after more statements.
		 *
		 * @return The module, or the diagnostics when the program has no functions.
		 * @throws std::logic_error If a statement assigns a variable of another function.
		 */
		[[nodiscard]] std::expected<ir::Module, DiagnosticBag> Build() const;

	private:
		std::string m_name;
		std::vector<std::unique_ptr<Function>> m_functions;
	};
} // namespace asmstudio
