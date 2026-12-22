#pragma once

#include <asmstudio/support/Types.h>

#include <functional>
#include <memory>
#include <variant>

namespace asmstudio
{
	class Variable;
	struct BinExpr;
	struct UnaryExpr;
	struct ConstExpr;
	struct VarExpr;

	/**
	 * @brief An expression tree; copies share their operator nodes.
	 */
	using ExprNode = std::variant<ConstExpr, VarExpr, std::shared_ptr<BinExpr>, std::shared_ptr<UnaryExpr>>;

	/**
	 * @brief A literal.
	 */
	struct ConstExpr
	{
		std::variant<int64_t, std::uint64_t, double, bool> value;
	};

	/**
	 * @brief A read of a variable, which must outlive the expression.
	 */
	struct VarExpr
	{
		std::reference_wrapper<const Variable> variable;
	};

	/**
	 * @brief A binary operator node.
	 */
	struct BinExpr
	{
		/**
		 * @brief Creates an empty node.
		 */
		BinExpr() = default;
		/**
		 * @brief Creates a node.
		 *
		 * @param operation Operator.
		 * @param left Left operand.
		 * @param right Right operand.
		 */
		BinExpr(const BinOp operation, ExprNode left, ExprNode right)
		: op{ operation }, leftOperand{ std::move(left) }, rightOperand{ std::move(right) }
		{}

		BinOp op{};
		ExprNode leftOperand;
		ExprNode rightOperand;
	};

	/**
	 * @brief A unary operator node.
	 */
	struct UnaryExpr
	{
		/**
		 * @brief Creates an empty node.
		 */
		UnaryExpr() = default;
		/**
		 * @brief Creates a node.
		 *
		 * @param operation Operator.
		 * @param value Operand.
		 */
		UnaryExpr(const UnaryOp operation, ExprNode value) : op{ operation }, operand{ std::move(value) } {}

		UnaryOp op{};
		ExprNode operand;
	};

	/**
	 * @brief Makes a signed integer literal.
	 *
	 * @param value Literal value.
	 * @return The expression.
	 */
	[[nodiscard]] inline ExprNode Expr(int64_t value)
	{
		return ConstExpr{ { value } };
	}
	/**
	 * @brief Makes a unsigned integer literal.
	 *
	 * @param value Literal value.
	 * @return The expression.
	 */
	[[nodiscard]] inline ExprNode Expr(std::uint64_t value)
	{
		return ConstExpr{ { value } };
	}
	/**
	 * @brief Makes a floating-point literal.
	 *
	 * @param value Literal value.
	 * @return The expression.
	 */
	[[nodiscard]] inline ExprNode Expr(double value)
	{
		return ConstExpr{ { value } };
	}

	/**
	 * @brief Makes a boolean literal.
	 *
	 * @param value Literal value.
	 * @return The expression.
	 */
	[[nodiscard]] inline ExprNode Expr(bool value)
	{
		return ConstExpr{ { value } };
	}
	/**
	 * @brief Reads a variable.
	 *
	 * @param variable Variable to read; it must outlive the expression.
	 * @return The expression.
	 */
	[[nodiscard]] inline ExprNode Expr(const Variable& variable)
	{
		return VarExpr{ std::cref(variable) };
	}

	/**
	 * @brief Builds the sum of two expressions.
	 *
	 * @param leftOperand Left side.
	 * @param rightOperand Right side.
	 * @return The expression.
	 */
	[[nodiscard]] inline ExprNode Add(ExprNode leftOperand, ExprNode rightOperand)
	{
		return std::make_shared<BinExpr>(BinOp::Add, std::move(leftOperand), std::move(rightOperand));
	}
	/**
	 * @brief Builds the difference of two expressions.
	 *
	 * @param leftOperand Left side.
	 * @param rightOperand Right side.
	 * @return The expression.
	 */
	[[nodiscard]] inline ExprNode Sub(ExprNode leftOperand, ExprNode rightOperand)
	{
		return std::make_shared<BinExpr>(BinOp::Sub, std::move(leftOperand), std::move(rightOperand));
	}
	/**
	 * @brief Builds the product of two expressions.
	 *
	 * @param leftOperand Left side.
	 * @param rightOperand Right side.
	 * @return The expression.
	 */
	[[nodiscard]] inline ExprNode Mul(ExprNode leftOperand, ExprNode rightOperand)
	{
		return std::make_shared<BinExpr>(BinOp::Mul, std::move(leftOperand), std::move(rightOperand));
	}
	/**
	 * @brief Builds the quotient of two expressions.
	 *
	 * @param leftOperand Left side.
	 * @param rightOperand Right side.
	 * @return The expression.
	 */
	[[nodiscard]] inline ExprNode Div(ExprNode leftOperand, ExprNode rightOperand)
	{
		return std::make_shared<BinExpr>(BinOp::Div, std::move(leftOperand), std::move(rightOperand));
	}
	/**
	 * @brief Builds the remainder of two expressions.
	 *
	 * @param leftOperand Left side.
	 * @param rightOperand Right side.
	 * @return The expression.
	 */
	[[nodiscard]] inline ExprNode Mod(ExprNode leftOperand, ExprNode rightOperand)
	{
		return std::make_shared<BinExpr>(BinOp::Mod, std::move(leftOperand), std::move(rightOperand));
	}

	/**
	 * @brief Negates an expression.
	 *
	 * @param operand Expression to negate.
	 * @return The expression.
	 */
	[[nodiscard]] inline ExprNode Neg(ExprNode operand)
	{
		return std::make_shared<UnaryExpr>(UnaryOp::Neg, std::move(operand));
	}
	/**
	 * @brief Inverts the bits of an expression.
	 *
	 * @param operand Expression to invert.
	 * @return The expression.
	 */
	[[nodiscard]] inline ExprNode BitNot(ExprNode operand)
	{
		return std::make_shared<UnaryExpr>(UnaryOp::BitNot, std::move(operand));
	}
} // namespace asmstudio
