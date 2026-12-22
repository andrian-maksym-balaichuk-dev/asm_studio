#pragma once

#include <asmstudio/dsl/Condition.h>
#include <asmstudio/support/Types.h>

#include <functional>
#include <string>
#include <string_view>
#include <variant>

namespace asmstudio
{
	/**
	 * @brief Initial value of a variable.
	 */
	using InitValue = std::variant<std::int64_t, std::uint64_t, double, bool>;

	/**
	 * @brief Makes a comparison operand from a variable.
	 *
	 * @param variable Variable to reference.
	 * @return The operand.
	 */
	inline Operand ToOperand(const Variable& variable)
	{
		return std::cref(variable);
	}
	/**
	 * @brief Makes a comparison operand from a literal.
	 *
	 * @tparam T Type of the literal.
	 * @param value Literal value.
	 * @return The operand.
	 */
	template <typename T>
	inline Operand ToOperand(T value)
	{
		return Operand{ value };
	}

	/**
	 * @brief A named, typed variable owned by a Function.
	 */
	class Variable
	{
	public:
		/**
		 * @brief Creates a variable.
		 *
		 * @param name Variable name.
		 * @param type Variable type.
		 * @param initialValue Value on entry.
		 */
		Variable(std::string name, DataType type, InitValue initialValue);

		/**
		 * @brief Gives the variable name.
		 *
		 * @return A view valid while the variable lives.
		 */
		[[nodiscard]] std::string_view Name() const noexcept;
		/**
		 * @brief Gives the variable type.
		 *
		 * @return The type.
		 */
		[[nodiscard]] DataType Type() const noexcept;
		/**
		 * @brief Gives the value on entry.
		 *
		 * @return The initial value.
		 */
		[[nodiscard]] const InitValue& InitVariant() const noexcept;

		/**
		 * @brief Builds a guard with this variable on the left.
		 *
		 * @param comparisonKind Comparison.
		 * @param rightOperand Right side.
		 * @return The condition.
		 */
		[[nodiscard]] Condition Compare(CmpKind comparisonKind, Operand rightOperand) const;

		/**
		 * @brief Builds the guard "variable is less than the operand". It does not compare now.
		 *
		 * @tparam T Variable or literal type.
		 * @param rightOperand Right side.
		 * @return The condition.
		 */
		template <typename T>
		[[nodiscard]] Condition operator<(const T& rightOperand) const
		{
			return Compare(CmpKind::Lt, ToOperand(rightOperand));
		}
		/**
		 * @brief Builds the guard "variable is less than or equal to the operand". It does not compare now.
		 *
		 * @tparam T Variable or literal type.
		 * @param rightOperand Right side.
		 * @return The condition.
		 */
		template <typename T>
		[[nodiscard]] Condition operator<=(const T& rightOperand) const
		{
			return Compare(CmpKind::Le, ToOperand(rightOperand));
		}
		/**
		 * @brief Builds the guard "variable is equal to the operand". It does not compare now.
		 *
		 * @tparam T Variable or literal type.
		 * @param rightOperand Right side.
		 * @return The condition.
		 */
		template <typename T>
		[[nodiscard]] Condition operator==(const T& rightOperand) const
		{
			return Compare(CmpKind::Eq, ToOperand(rightOperand));
		}
		/**
		 * @brief Builds the guard "variable is not equal to the operand". It does not compare now.
		 *
		 * @tparam T Variable or literal type.
		 * @param rightOperand Right side.
		 * @return The condition.
		 */
		template <typename T>
		[[nodiscard]] Condition operator!=(const T& rightOperand) const
		{
			return Compare(CmpKind::Ne, ToOperand(rightOperand));
		}
		/**
		 * @brief Builds the guard "variable is greater than or equal to the operand". It does not compare now.
		 *
		 * @tparam T Variable or literal type.
		 * @param rightOperand Right side.
		 * @return The condition.
		 */
		template <typename T>
		[[nodiscard]] Condition operator>=(const T& rightOperand) const
		{
			return Compare(CmpKind::Ge, ToOperand(rightOperand));
		}
		/**
		 * @brief Builds the guard "variable is greater than the operand". It does not compare now.
		 *
		 * @tparam T Variable or literal type.
		 * @param rightOperand Right side.
		 * @return The condition.
		 */
		template <typename T>
		[[nodiscard]] Condition operator>(const T& rightOperand) const
		{
			return Compare(CmpKind::Gt, ToOperand(rightOperand));
		}

	private:
		std::string m_name;
		DataType m_type;
		InitValue m_init;
	};
} // namespace asmstudio
