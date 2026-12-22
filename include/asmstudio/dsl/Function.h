#pragma once

#include <asmstudio/dsl/Condition.h>
#include <asmstudio/dsl/Expr.h>
#include <asmstudio/dsl/Stmt.h>
#include <asmstudio/dsl/Variable.h>

#include <concepts>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace asmstudio
{
	class Function
	{
	public:
		explicit Function(std::string name);

		[[nodiscard]] std::string_view Name() const noexcept;

		Variable& CreateInt8(std::string name, int8_t initialValue = 0);
		Variable& CreateInt16(std::string name, int16_t initialValue = 0);
		Variable& CreateInt(std::string name, int32_t initialValue = 0);
		Variable& CreateInt64(std::string name, int64_t initialValue = 0);
		Variable& CreateUInt32(std::string name, uint32_t initialValue = 0);
		Variable& CreateUInt64(std::string name, uint64_t initialValue = 0);
		Variable& CreateFloat(std::string name, float initialValue = 0.F);
		Variable& CreateDouble(std::string name, double initialValue = 0.0);
		Variable& CreateBool(std::string name, bool initialValue = false);
		Variable& CreatePtr(std::string name, uint64_t initialAddress = 0);

		[[nodiscard]] std::span<const std::unique_ptr<Variable>> Variables() const noexcept;

		void Assign(Variable& target, ExprNode value);

		void WhileLoop(const Condition cond, std::invocable auto&& body)
		{
			std::vector<Stmt> bodyStmts{};
			auto& prev{ m_currentBody.get() };
			m_currentBody = std::ref(bodyStmts);
			body();
			m_currentBody = std::ref(prev);
			PushStmt(Stmt{ WhileStmt{ .condition = cond, .body = std::move(bodyStmts) } });
		}

		void If(Condition cond, std::invocable auto&& thenBody)
		{
			IfElse(std::move(cond), std::forward<decltype(thenBody)>(thenBody), [] {});
		}

		void IfElse(const Condition cond, std::invocable auto&& thenBody, std::invocable auto&& elseBody)
		{
			std::vector<Stmt> thenStmts{};
			std::vector<Stmt> elseStmts{};
			auto& prev{ m_currentBody.get() };
			m_currentBody = std::ref(thenStmts);
			thenBody();
			m_currentBody = std::ref(elseStmts);
			elseBody();
			m_currentBody = std::ref(prev);
			PushStmt(Stmt{ IfStmt{ .condition = cond, .thenBody = std::move(thenStmts), .elseBody = std::move(elseStmts) } });
		}

		void Return(std::optional<ExprNode> value = std::nullopt);
		void Call(std::string_view callee, std::vector<ExprNode> arguments = {});

		[[nodiscard]] std::span<const Stmt> Statements() const noexcept;

	private:
		Variable& MakeVar(std::string name, DataType type, InitValue initialValue);
		void PushStmt(Stmt statement) const;

		std::string m_name;
		std::vector<std::unique_ptr<Variable>> m_vars;
		std::vector<Stmt> m_stmts;
		std::reference_wrapper<std::vector<Stmt>> m_currentBody{ m_stmts };
	};
} // namespace asmstudio
