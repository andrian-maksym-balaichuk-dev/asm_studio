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
	/**
	 * @brief Statements and variables of one function built through the C++ API.
	 */
	class Function
	{
	public:
		/**
		 * @brief Creates an empty function.
		 *
		 * @param name Name used to run and to call it.
		 */
		explicit Function(std::string name);

		/**
		 * @brief Gives the function name.
		 *
		 * @return A view valid while the function lives.
		 */
		[[nodiscard]] std::string_view Name() const noexcept;

		/**
		 * @brief Declares a 8-bit integer variable.
		 *
		 * @param name Name, unique within the function.
		 * @param initialValue Value on entry.
		 * @return A reference owned by the function.
		 */
		Variable& CreateInt8(std::string name, int8_t initialValue = 0);
		/**
		 * @brief Declares a 16-bit integer variable.
		 *
		 * @param name Name, unique within the function.
		 * @param initialValue Value on entry.
		 * @return A reference owned by the function.
		 */
		Variable& CreateInt16(std::string name, int16_t initialValue = 0);
		/**
		 * @brief Declares a 32-bit integer variable.
		 *
		 * @param name Name, unique within the function.
		 * @param initialValue Value on entry.
		 * @return A reference owned by the function.
		 */
		Variable& CreateInt(std::string name, int32_t initialValue = 0);
		/**
		 * @brief Declares a 64-bit integer variable.
		 *
		 * @param name Name, unique within the function.
		 * @param initialValue Value on entry.
		 * @return A reference owned by the function.
		 */
		Variable& CreateInt64(std::string name, int64_t initialValue = 0);
		/**
		 * @brief Declares a unsigned 32-bit integer variable.
		 *
		 * @param name Name, unique within the function.
		 * @param initialValue Value on entry.
		 * @return A reference owned by the function.
		 */
		Variable& CreateUInt32(std::string name, uint32_t initialValue = 0);
		/**
		 * @brief Declares a unsigned 64-bit integer variable.
		 *
		 * @param name Name, unique within the function.
		 * @param initialValue Value on entry.
		 * @return A reference owned by the function.
		 */
		Variable& CreateUInt64(std::string name, uint64_t initialValue = 0);
		/**
		 * @brief Declares a single-precision variable.
		 *
		 * @param name Name, unique within the function.
		 * @param initialValue Value on entry.
		 * @return A reference owned by the function.
		 */
		Variable& CreateFloat(std::string name, float initialValue = 0.F);
		/**
		 * @brief Declares a double-precision variable.
		 *
		 * @param name Name, unique within the function.
		 * @param initialValue Value on entry.
		 * @return A reference owned by the function.
		 */
		Variable& CreateDouble(std::string name, double initialValue = 0.0);
		/**
		 * @brief Declares a boolean variable.
		 *
		 * @param name Name, unique within the function.
		 * @param initialValue Value on entry.
		 * @return A reference owned by the function.
		 */
		Variable& CreateBool(std::string name, bool initialValue = false);
		/**
		 * @brief Declares a pointer variable.
		 *
		 * @param name Name, unique within the function.
		 * @param initialAddress Value on entry.
		 * @return A reference owned by the function.
		 */
		Variable& CreatePtr(std::string name, uint64_t initialAddress = 0);

		/**
		 * @brief Gives the variables in declaration order.
		 *
		 * @return A view that the next Create call invalidates.
		 */
		[[nodiscard]] std::span<const std::unique_ptr<Variable>> Variables() const noexcept;

		/**
		 * @brief Appends an assignment.
		 *
		 * @param target Variable of this function; Program::Build() throws for any other.
		 * @param value Expression to store.
		 */
		void Assign(Variable& target, ExprNode value);

		/**
		 * @brief Appends a loop. Statements added while body runs go into the loop.
		 *
		 * @param cond Checked before each iteration.
		 * @param body Callable that builds the loop body; it runs once, now.
		 */
		void WhileLoop(const Condition cond, std::invocable auto&& body)
		{
			std::vector<Stmt> bodyStmts{};
			auto& prev{ m_currentBody.get() };
			m_currentBody = std::ref(bodyStmts);
			body();
			m_currentBody = std::ref(prev);
			PushStmt(Stmt{ WhileStmt{ .condition = cond, .body = std::move(bodyStmts) } });
		}

		/**
		 * @brief Appends a branch without an else part.
		 *
		 * @param cond Guard.
		 * @param thenBody Callable that builds the branch; it runs once, now.
		 */
		void If(Condition cond, std::invocable auto&& thenBody)
		{
			IfElse(std::move(cond), std::forward<decltype(thenBody)>(thenBody), [] {});
		}

		/**
		 * @brief Appends a two-way branch.
		 *
		 * @param cond Guard.
		 * @param thenBody Callable that builds the true branch; it runs once, now.
		 * @param elseBody Callable that builds the false branch; it runs once, now.
		 */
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

		/**
		 * @brief Appends a return.
		 *
		 * @param value Returned expression, or nothing for a void return.
		 */
		void Return(std::optional<ExprNode> value = std::nullopt);
		/**
		 * @brief Appends a call. The simulator does not pass the arguments to the callee yet.
		 *
		 * @param callee Name of a function in the same program.
		 * @param arguments Argument expressions.
		 */
		void Call(std::string_view callee, std::vector<ExprNode> arguments = {});

		/**
		 * @brief Gives the top-level statements in order.
		 *
		 * @return A view that adding a statement invalidates.
		 */
		[[nodiscard]] std::span<const Stmt> Statements() const noexcept;

	private:
		/**
		 * @brief Creates and stores a variable.
		 *
		 * @param name Variable name.
		 * @param type Variable type.
		 * @param initialValue Value on entry.
		 * @return The new variable.
		 */
		Variable& MakeVar(std::string name, DataType type, InitValue initialValue);
		/**
		 * @brief Appends to the body being built, which may be a nested one.
		 *
		 * @param statement Statement to append.
		 */
		void PushStmt(Stmt statement) const;

		std::string m_name;
		std::vector<std::unique_ptr<Variable>> m_vars;
		std::vector<Stmt> m_stmts;
		std::reference_wrapper<std::vector<Stmt>> m_currentBody{ m_stmts };
	};
} // namespace asmstudio
