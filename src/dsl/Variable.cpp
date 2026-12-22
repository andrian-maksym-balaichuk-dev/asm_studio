#include <asmstudio/dsl/Variable.h>

#include <asmstudio/dsl/Condition.h>

namespace asmstudio
{
	Variable::Variable(std::string name, const DataType type, const InitValue initialValue)
	: m_name{ std::move(name) }, m_type{ type }, m_init{ initialValue }
	{}

	std::string_view Variable::Name() const noexcept
	{
		return m_name;
	}
	DataType Variable::Type() const noexcept
	{
		return m_type;
	}
	const InitValue& Variable::InitVariant() const noexcept
	{
		return m_init;
	}

	Condition Variable::Compare(const CmpKind comparisonKind, const Operand rightOperand) const
	{
		return Condition{ .leftOperand = std::cref(*this), .comparisonKind = comparisonKind, .rightOperand = rightOperand };
	}
} // namespace asmstudio
