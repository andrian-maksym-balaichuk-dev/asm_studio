#pragma once

#include <asmstudio/dsl/Condition.h>
#include <asmstudio/dsl/Expr.h>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace asmstudio
{
	class Variable;
	class Stmt;

	/**
	 * @brief Stores an expression in a variable.
	 */
	struct AssignStmt
	{
		std::reference_wrapper<Variable> target;
		ExprNode value;
	};
	/**
	 * @brief Repeats body while condition holds.
	 */
	struct WhileStmt
	{
		Condition condition;
		std::vector<Stmt> body;
	};
	/**
	 * @brief Runs one of two bodies.
	 */
	struct IfStmt
	{
		Condition condition;
		std::vector<Stmt> thenBody;
		std::vector<Stmt> elseBody;
	};
	/**
	 * @brief Returns from the function.
	 */
	struct ReturnStmt
	{
		std::optional<ExprNode> value;
	};
	/**
	 * @brief Calls a function by name and drops its result.
	 */
	struct CallStmt
	{
		std::string callee;
		std::vector<ExprNode> arguments;
	};

	/**
	 * @brief Any statement. Copies share the node, so a change through one shows in all.
	 */
	class Stmt
	{
	public:
		/**
		 * @brief The possible statement kinds.
		 */
		using Variant = std::variant<AssignStmt, WhileStmt, IfStmt, ReturnStmt, CallStmt>;

		/**
		 * @brief Wraps a concrete statement.
		 *
		 * @tparam T One of the Variant alternatives.
		 * @param statement Statement to store.
		 */
		template <typename T>
		explicit Stmt(T statement) : m_impl{ std::make_shared<Variant>(std::move(statement)) }
		{}

		/**
		 * @brief Gives the stored statement.
		 *
		 * @return The statement.
		 */
		[[nodiscard]] const Variant& Node() const noexcept
		{
			return *m_impl;
		}
		/**
		 * @brief Gives the stored statement for editing.
		 *
		 * @return The statement.
		 */
		[[nodiscard]] Variant& Node() noexcept
		{
			return *m_impl;
		}

	private:
		std::shared_ptr<Variant> m_impl;
	};
} // namespace asmstudio
