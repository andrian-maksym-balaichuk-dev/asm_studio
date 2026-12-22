#pragma once

#include <asmstudio/ir/Module.h>

#include <concepts>
#include <string_view>

namespace asmstudio
{
	template <typename P>
	concept Pass = requires(P pass, ir::Function& function) {
		{ pass.Run(function) } -> std::same_as<bool>;
		{ pass.Name() } -> std::convertible_to<std::string_view>;
	};

} // namespace asmstudio
