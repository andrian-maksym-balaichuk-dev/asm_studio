#pragma once

#include <asmstudio/ir/Module.h>

#include <concepts>
#include <string_view>

namespace asmstudio
{
	/**
	 * @brief An optimization pass: Run() changes a function and returns whether it did; Name() identifies it.
	 */
	template <typename P>
	concept Pass = requires(P pass, ir::Function& function) {
		{ pass.Run(function) } -> std::same_as<bool>;
		{ pass.Name() } -> std::convertible_to<std::string_view>;
	};

} // namespace asmstudio
