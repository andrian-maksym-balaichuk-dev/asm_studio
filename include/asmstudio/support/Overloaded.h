#pragma once

namespace asmstudio
{
	// Visitor built from lambdas, for std::visit.
	template <typename... Ts>
	struct Overloaded : Ts...
	{
		using Ts::operator()...;
	};
} // namespace asmstudio
