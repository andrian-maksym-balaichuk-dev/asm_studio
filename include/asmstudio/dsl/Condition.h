#pragma once

#include <asmstudio/support/Types.h>

#include <functional>
#include <variant>

namespace asmstudio
{
	class Variable;

	/**
	 * @brief A variable or a literal on one side of a comparison.
	 */
	using Operand = std::variant<std::reference_wrapper<const Variable>, std::int64_t, std::uint64_t, double, bool>;

	/**
	 * @brief Guard of a loop or branch. Variable operands are references into the owning Function.
	 */
	struct Condition
	{
		Operand leftOperand;
		CmpKind comparisonKind;
		Operand rightOperand;
	};
} // namespace asmstudio
