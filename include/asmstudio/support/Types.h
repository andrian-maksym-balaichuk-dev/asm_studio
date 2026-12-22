#pragma once

#include <cstdint>
#include <string_view>

namespace asmstudio
{
	/**
	 * @brief Strong id of a register.
	 */
	struct RegisterId
	{
		std::uint16_t value{};
		auto operator<=>(const RegisterId&) const noexcept = default; /**< Orders by value. */
	};
	/**
	 * @brief Strong id of a basic block, unique within one function.
	 */
	struct BlockId
	{
		std::uint32_t value{};
		auto operator<=>(const BlockId&) const noexcept = default; /**< Orders by value. */
	};
	/**
	 * @brief Strong id of a value: the index into ir::Function::values.
	 */
	struct ValueId
	{
		std::uint32_t value{};
		auto operator<=>(const ValueId&) const noexcept = default; /**< Orders by value. */
	};
	/**
	 * @brief Strong id of an instruction.
	 */
	struct InstrId
	{
		std::uint32_t value{};
		auto operator<=>(const InstrId&) const noexcept = default; /**< Orders by value. */
	};

	/**
	 * @brief Type of an IR value.
	 */
	enum class DataType : std::uint8_t
	{
		Int8,
		Int16,
		Int32,
		Int64,
		UInt8,
		UInt16,
		UInt32,
		UInt64,
		Float32,
		Float64,
		Bool,
		Ptr,
		Void,
	};

	/**
	 * @brief Which passes run. Experimental runs the same passes as Aggressive.
	 */
	enum class OptimizationLevel : std::uint8_t
	{
		None,
		Basic,
		Aggressive,
		Experimental,
	};

	/**
	 * @brief Binary operator of a DSL expression.
	 */
	enum class BinOp : std::uint8_t
	{
		Add,
		Sub,
		Mul,
		Div,
		Mod,
		And,
		Or,
		Xor,
		Shl,
		Shr,
	};

	/**
	 * @brief Unary operator of a DSL expression.
	 */
	enum class UnaryOp : std::uint8_t
	{
		Neg,
		Not,
		BitNot,
	};

	/**
	 * @brief Comparison of the left operand with the right one.
	 */
	enum class CmpKind : std::uint8_t
	{
		Lt,
		Le,
		Eq,
		Ne,
		Ge,
		Gt,
	};

	/**
	 * @brief Checks for an integer-like type; Bool and Ptr count.
	 *
	 * @param t Type to test.
	 * @return True for every type except floats and Void.
	 */
	[[nodiscard]] constexpr bool IsIntegerType(const DataType t) noexcept
	{
		switch (t)
		{
		case DataType::Int8:
		case DataType::Int16:
		case DataType::Int32:
		case DataType::Int64:
		case DataType::UInt8:
		case DataType::UInt16:
		case DataType::UInt32:
		case DataType::UInt64:
		case DataType::Bool:
		case DataType::Ptr: return true;
		case DataType::Float32:
		case DataType::Float64:
		case DataType::Void: return false;
		}
	}

	/**
	 * @brief Checks for a floating-point type.
	 *
	 * @param t Type to test.
	 * @return True for Float32 and Float64.
	 */
	[[nodiscard]] constexpr bool IsFloatType(const DataType t) noexcept
	{
		return t == DataType::Float32 || t == DataType::Float64;
	}

	/**
	 * @brief Checks for a signed integer type.
	 *
	 * @param t Type to test.
	 * @return True for Int8 to Int64.
	 */
	[[nodiscard]] constexpr bool IsSignedType(const DataType t) noexcept
	{
		return t == DataType::Int8 || t == DataType::Int16 || t == DataType::Int32 || t == DataType::Int64;
	}

	/**
	 * @brief Gives the short name used in listings.
	 *
	 * @param t Type to name.
	 * @return A name such as "i32".
	 */
	[[nodiscard]] constexpr std::string_view DataTypeName(const DataType t) noexcept
	{
		switch (t)
		{
		case DataType::Int8: return "i8";
		case DataType::Int16: return "i16";
		case DataType::Int32: return "i32";
		case DataType::Int64: return "i64";
		case DataType::UInt8: return "u8";
		case DataType::UInt16: return "u16";
		case DataType::UInt32: return "u32";
		case DataType::UInt64: return "u64";
		case DataType::Float32: return "f32";
		case DataType::Float64: return "f64";
		case DataType::Bool: return "bool";
		case DataType::Ptr: return "ptr";
		case DataType::Void: return "void";
		}
		return "?";
	}

	/**
	 * @brief Gives the short name used in listings.
	 *
	 * @param k Comparison to name.
	 * @return A name such as "lt".
	 */
	[[nodiscard]] constexpr std::string_view CmpKindName(const CmpKind k) noexcept
	{
		switch (k)
		{
		case CmpKind::Lt: return "lt";
		case CmpKind::Le: return "le";
		case CmpKind::Eq: return "eq";
		case CmpKind::Ne: return "ne";
		case CmpKind::Ge: return "ge";
		case CmpKind::Gt: return "gt";
		}
		return "?";
	}

	/**
	 * @brief Gives the short name used in listings.
	 *
	 * @param op Operator to name.
	 * @return A name such as "add".
	 */
	[[nodiscard]] constexpr std::string_view BinOpName(const BinOp op) noexcept
	{
		switch (op)
		{
		case BinOp::Add: return "add";
		case BinOp::Sub: return "sub";
		case BinOp::Mul: return "mul";
		case BinOp::Div: return "div";
		case BinOp::Mod: return "mod";
		case BinOp::And: return "and";
		case BinOp::Or: return "or";
		case BinOp::Xor: return "xor";
		case BinOp::Shl: return "shl";
		case BinOp::Shr: return "shr";
		}
		return "?";
	}
} // namespace asmstudio
