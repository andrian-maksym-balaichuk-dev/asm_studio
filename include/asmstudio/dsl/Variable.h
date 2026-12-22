#pragma once

#include <asmstudio/dsl/Condition.h>
#include <asmstudio/support/Types.h>

#include <functional>
#include <string>
#include <string_view>
#include <variant>

namespace asmstudio
{
	using InitValue = std::variant<std::int64_t, std::uint64_t, double, bool>;

	inline Operand ToOperand(const Variable& variable)
	{
		return std::cref(variable);
	}
	template <typename T>
	inline Operand ToOperand(T value)
	{
		return Operand{ value };
	}

	class Variable
	{
	public:
		Variable(std::string name, DataType type, InitValue initialValue);

		[[nodiscard]] std::string_view Name() const noexcept;
		[[nodiscard]] DataType Type() const noexcept;
		[[nodiscard]] const InitValue& InitVariant() const noexcept;

		[[nodiscard]] Condition Compare(CmpKind comparisonKind, Operand rightOperand) const;

		template <typename T>
		[[nodiscard]] Condition operator<(const T& rightOperand) const
		{
			return Compare(CmpKind::Lt, ToOperand(rightOperand));
		}
		template <typename T>
		[[nodiscard]] Condition operator<=(const T& rightOperand) const
		{
			return Compare(CmpKind::Le, ToOperand(rightOperand));
		}
		template <typename T>
		[[nodiscard]] Condition operator==(const T& rightOperand) const
		{
			return Compare(CmpKind::Eq, ToOperand(rightOperand));
		}
		template <typename T>
		[[nodiscard]] Condition operator!=(const T& rightOperand) const
		{
			return Compare(CmpKind::Ne, ToOperand(rightOperand));
		}
		template <typename T>
		[[nodiscard]] Condition operator>=(const T& rightOperand) const
		{
			return Compare(CmpKind::Ge, ToOperand(rightOperand));
		}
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
