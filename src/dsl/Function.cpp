#include <asmstudio/dsl/Function.h>
#include <span>

#include <utility>

namespace asmstudio
{
	Function::Function(std::string name) : m_name{ std::move(name) }, m_currentBody{ m_stmts } {}

	std::string_view Function::Name() const noexcept
	{
		return m_name;
	}

	Variable& Function::MakeVar(std::string name, DataType type, const InitValue initialValue)
	{
		m_vars.push_back(std::make_unique<Variable>(std::move(name), type, initialValue));
		return *m_vars.back();
	}

	Variable& Function::CreateInt8(std::string name, const std::int8_t initialValue)
	{
		return MakeVar(std::move(name), DataType::Int8, InitValue{ static_cast<int64_t>(initialValue) });
	}
	Variable& Function::CreateInt16(std::string name, const std::int16_t initialValue)
	{
		return MakeVar(std::move(name), DataType::Int16, InitValue{ static_cast<int64_t>(initialValue) });
	}
	Variable& Function::CreateInt(std::string name, const std::int32_t initialValue)
	{
		return MakeVar(std::move(name), DataType::Int32, InitValue{ static_cast<int64_t>(initialValue) });
	}
	Variable& Function::CreateInt64(std::string name, const std::int64_t initialValue)
	{
		return MakeVar(std::move(name), DataType::Int64, InitValue{ initialValue });
	}
	Variable& Function::CreateUInt32(std::string name, const std::uint32_t initialValue)
	{
		return MakeVar(std::move(name), DataType::UInt32, InitValue{ static_cast<uint64_t>(initialValue) });
	}
	Variable& Function::CreateUInt64(std::string name, const std::uint64_t initialValue)
	{
		return MakeVar(std::move(name), DataType::UInt64, InitValue{ initialValue });
	}
	Variable& Function::CreateFloat(std::string name, const float initialValue)
	{
		return MakeVar(std::move(name), DataType::Float32, InitValue{ static_cast<double>(initialValue) });
	}
	Variable& Function::CreateDouble(std::string name, const double initialValue)
	{
		return MakeVar(std::move(name), DataType::Float64, InitValue{ initialValue });
	}
	Variable& Function::CreateBool(std::string name, const bool initialValue)
	{
		return MakeVar(std::move(name), DataType::Bool, InitValue{ initialValue });
	}
	Variable& Function::CreatePtr(std::string name, const std::uint64_t initialAddress)
	{
		return MakeVar(std::move(name), DataType::Ptr, InitValue{ initialAddress });
	}

	std::span<const std::unique_ptr<Variable>> Function::Variables() const noexcept
	{
		return m_vars;
	}

	void Function::PushStmt(Stmt statement) const
	{
		m_currentBody.get().push_back(std::move(statement));
	}

	void Function::Assign(Variable& target, ExprNode value)
	{
		PushStmt(Stmt{ AssignStmt{ .target = std::ref(target), .value = std::move(value) } });
	}

	void Function::Return(std::optional<ExprNode> value)
	{
		PushStmt(Stmt{ ReturnStmt{ std::move(value) } });
	}

	void Function::Call(std::string_view callee, std::vector<ExprNode> arguments)
	{
		PushStmt(Stmt{ CallStmt{ .callee = std::string(callee), .arguments = std::move(arguments) } });
	}

	std::span<const Stmt> Function::Statements() const noexcept
	{
		return m_stmts;
	}
} // namespace asmstudio
