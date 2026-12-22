#pragma once

#include <asmstudio/support/Types.h>
#include <cstdint>

#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

namespace asmstudio::ir
{
	using Constant = std::variant<int64_t, std::uint64_t, double, bool>;

	enum class Op : std::uint8_t
	{
		Const, // output = constant
		Copy,  // output = input[0]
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
		Neg,
		Not,
		Cmp,    // output = bool; cmpKind set; inputs = [lhs, rhs]
		Jmp,    // unconditional; trueTarget set
		BrTrue, // inputs = [cond]; trueTarget = then, falseTarget = else
		Call,   // callee set; inputs = args; output = return value (optional)
		Ret,    // inputs = [value] (optional)
		Load,   // inputs = [addr]; output = value
		Store,  // inputs = [addr, value]
	};

	[[nodiscard]] constexpr std::string_view OpName(Op opcode) noexcept
	{
		switch (opcode)
		{
		case Op::Const: return "const";
		case Op::Copy: return "copy";
		case Op::Add: return "add";
		case Op::Sub: return "sub";
		case Op::Mul: return "mul";
		case Op::Div: return "div";
		case Op::Mod: return "mod";
		case Op::And: return "and";
		case Op::Or: return "or";
		case Op::Xor: return "xor";
		case Op::Shl: return "shl";
		case Op::Shr: return "shr";
		case Op::Neg: return "neg";
		case Op::Not: return "not";
		case Op::Cmp: return "cmp";
		case Op::Jmp: return "jmp";
		case Op::BrTrue: return "brtrue";
		case Op::Call: return "call";
		case Op::Ret: return "ret";
		case Op::Load: return "load";
		case Op::Store: return "store";
		}
		return "?";
	}

	[[nodiscard]] constexpr bool IsArithmeticOp(Op opcode) noexcept
	{
		switch (opcode)
		{
		case Op::Add:
		case Op::Sub:
		case Op::Mul:
		case Op::Div:
		case Op::Mod:
		case Op::Neg:
		case Op::And:
		case Op::Or:
		case Op::Xor:
		case Op::Shl:
		case Op::Shr: return true;
		case Op::Const:
		case Op::Copy:
		case Op::Not:
		case Op::Cmp:
		case Op::Jmp:
		case Op::BrTrue:
		case Op::Call:
		case Op::Ret:
		case Op::Load:
		case Op::Store: return false;
		}
	}

	struct Value
	{
		DataType type{ DataType::Void };
		std::optional<Constant> constant; // set only for Const instructions
	};

	struct Instr
	{
		Op op{ Op::Const };
		std::vector<ValueId> inputs;
		std::optional<ValueId> output;
		std::optional<BlockId> trueTarget;
		std::optional<BlockId> falseTarget;
		std::optional<std::string> callee; // for Call
		std::optional<CmpKind> cmpKind;    // for Cmp
		std::optional<Constant> constVal;  // for Const — mirrors Value::constant

		[[nodiscard]] constexpr std::string_view OpName() const noexcept
		{
			return ir::OpName(op);
		}

		[[nodiscard]] constexpr bool IsArithmetic() const noexcept
		{
			return IsArithmeticOp(op);
		}

		[[nodiscard]] constexpr bool IsTerminator() const noexcept
		{
			return op == Op::Jmp || op == Op::BrTrue || op == Op::Ret;
		}
	};

	struct Block
	{
		std::string name;
		BlockId id;
		std::vector<Instr> instrs;

		[[nodiscard]] bool Empty() const noexcept
		{
			return instrs.empty();
		}
	};

	struct Function
	{
		std::string name;
		std::vector<Block> blocks;
		std::vector<Value> values;                                 // indexed by ValueId::value
		std::unordered_map<std::uint32_t, std::size_t> blockIndex; // blockId.value → index in blocks

		[[nodiscard]] const Block* EntryBlock() const noexcept
		{
			return blocks.empty() ? nullptr : &blocks.front();
		}

		[[nodiscard]] Block* EntryBlock() noexcept
		{
			return blocks.empty() ? nullptr : &blocks.front();
		}

		[[nodiscard]] const Block* FindBlock(BlockId blockId) const noexcept;
		[[nodiscard]] Block* FindBlock(BlockId blockId) noexcept;

		void RebuildBlockIndex();
	};

	struct Module
	{
		std::string name;
		std::vector<Function> functions;

		[[nodiscard]] const Function* FindFunction(std::string_view functionName) const noexcept;
		[[nodiscard]] Function* FindFunction(std::string_view functionName) noexcept;
	};

	// Assembly-like listing of the module.
	[[nodiscard]] std::string ToText(const Module& module);

	struct ValueIdHash
	{
		[[nodiscard]] std::size_t operator()(const ValueId id) const noexcept
		{
			return std::hash<std::uint32_t>{}(id.value);
		}
	};

	struct BlockIdHash
	{
		[[nodiscard]] std::size_t operator()(const BlockId id) const noexcept
		{
			return std::hash<std::uint32_t>{}(id.value);
		}
	};
} // namespace asmstudio::ir
