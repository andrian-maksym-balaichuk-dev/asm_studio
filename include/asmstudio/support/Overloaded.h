#pragma once

namespace asmstudio
{
	/**
	 * @brief Combines lambdas into one visitor for std::visit.
	 *
	 * @tparam Ts Callable types to inherit from.
	 */
	template <typename... Ts>
	struct Overloaded : Ts...
	{
		using Ts::operator()...;
	};
} // namespace asmstudio
