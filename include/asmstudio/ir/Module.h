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
	/**
	 * @brief A literal carried by a Const instruction.
	 */
	using Constant = std::variant<int64_t, std::uint64_t, double, bool>;

	/**
	 * @brief Operation of an IR instruction.
	 */
	enum class Op : std::uint8_t
	{
		Const, /**< output = constant */
		Copy,  /**< output = input[0] */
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
		Cmp,    /**< output = bool; cmpKind set; inputs = [lhs, rhs] */
		Jmp,    /**< unconditional; trueTarget set */
		BrTrue, /**< inputs = [cond]; trueTarget = then, falseTarget = else */
		Call, /**< callee set; inputs = args; output = return value (optional). Without callee: trueTarget = subroutine in this function, falseTarget = where its Ret comes back to */
		Ret,  /**< inputs = [value] (optional). After a local Call it returns there instead of ending the function */
		Load, /**< inputs = [addr]; output = value */
		Store, /**< inputs = [addr, value] */
		Push,  /**< inputs = [value] */
		Pop,   /**< output = the value pushed last */
	};

	/**
	 * @brief Gives the mnemonic used in listings.
	 *
	 * @param opcode Operation to name.
	 * @return A name such as "brtrue".
	 */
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
		case Op::Push: return "push";
		case Op::Pop: return "pop";
		}
		return "?";
	}

	/**
	 * @brief Checks for an arithmetic, bitwise or shift operation; Not is excluded.
	 *
	 * @param opcode Operation to test.
	 * @return True if the operation computes a number.
	 */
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
		case Op::Store:
		case Op::Push:
		case Op::Pop: return false;
		}
	}

	/**
	 * @brief A slot an instruction writes. The IR is not SSA: a value may be written more than once.
	 */
	struct Value
	{
		DataType type{ DataType::Void };
		std::optional<Constant> constant; /**< set only for Const instructions */
		// NOLINTNEXTLINE(readability-redundant-member-init): lets { type, constant } omit it without a warning.
		std::string name{}; /**< source name such as "r0"; empty for temporaries */
	};

	/**
	 * @brief One instruction; which optional fields are set depends on op.
	 */
	struct Instr
	{
		Op op{ Op::Const };
		std::vector<ValueId> inputs;
		std::optional<ValueId> output;
		std::optional<BlockId> trueTarget;
		std::optional<BlockId> falseTarget;
		std::optional<std::string> callee; /**< for Call */
		std::optional<CmpKind> cmpKind;    /**< for Cmp */
		std::optional<Constant> constVal;  /**< for Const — mirrors Value::constant */
		std::uint32_t line{};              /**< 1-based source line; 0 for generated instructions */

		/**
		 * @brief Gives the mnemonic of op.
		 *
		 * @return A name such as "add".
		 */
		[[nodiscard]] constexpr std::string_view OpName() const noexcept
		{
			return ir::OpName(op);
		}

		/**
		 * @brief Checks op with IsArithmeticOp().
		 *
		 * @return True if the instruction computes a number.
		 */
		[[nodiscard]] constexpr bool IsArithmetic() const noexcept
		{
			return IsArithmeticOp(op);
		}

		/**
		 * @brief Checks whether the instruction ends a block.
		 *
		 * @return True for Jmp, BrTrue, Ret and a local Call.
		 */
		[[nodiscard]] constexpr bool IsTerminator() const noexcept
		{
			return op == Op::Jmp || op == Op::BrTrue || op == Op::Ret || (op == Op::Call && trueTarget.has_value());
		}
	};

	/**
	 * @brief A basic block: instructions run in order.
	 */
	struct Block
	{
		std::string name;
		BlockId id;
		std::vector<Instr> instrs;

		/**
		 * @brief Checks for a block without instructions.
		 *
		 * @return True if instrs is empty.
		 */
		[[nodiscard]] bool Empty() const noexcept
		{
			return instrs.empty();
		}
	};

	/**
	 * @brief A function as a list of blocks; the first block is the entry.
	 */
	struct Function
	{
		std::string name;
		std::vector<Block> blocks;
		std::vector<Value> values;                                 /**< indexed by ValueId::value */
		std::unordered_map<std::uint32_t, std::size_t> blockIndex; /**< blockId.value → index in blocks */

		/**
		 * @brief Gives the block where execution starts.
		 *
		 * @return The first block, or nullptr without blocks.
		 */
		[[nodiscard]] const Block* EntryBlock() const noexcept
		{
			return blocks.empty() ? nullptr : &blocks.front();
		}

		/**
		 * @brief Gives the block where execution starts.
		 *
		 * @return The first block, or nullptr without blocks.
		 */
		[[nodiscard]] Block* EntryBlock() noexcept
		{
			return blocks.empty() ? nullptr : &blocks.front();
		}

		/**
		 * @brief Looks a block up by id, through blockIndex when it is filled.
		 *
		 * @param blockId Id to find.
		 * @return The block, or nullptr.
		 */
		[[nodiscard]] const Block* FindBlock(BlockId blockId) const noexcept;
		/**
		 * @brief Looks a block up by id, through blockIndex when it is filled.
		 *
		 * @param blockId Id to find.
		 * @return The block, or nullptr.
		 */
		[[nodiscard]] Block* FindBlock(BlockId blockId) noexcept;

		/**
		 * @brief Checks for calls into this function's own blocks.
		 *
		 * @return True if any Call has a target block.
		 */
		[[nodiscard]] bool HasLocalCalls() const noexcept;

		/**
		 * @brief Refills blockIndex. Call it after adding, removing or reordering blocks.
		 */
		void RebuildBlockIndex();
	};

	/**
	 * @brief A program: the unit every backend, pass and tool consumes.
	 */
	struct Module
	{
		std::string name;
		std::vector<Function> functions;

		/**
		 * @brief Looks a function up by name.
		 *
		 * @param functionName Name to find.
		 * @return The function, or nullptr.
		 */
		[[nodiscard]] const Function* FindFunction(std::string_view functionName) const noexcept;
		/**
		 * @brief Looks a function up by name.
		 *
		 * @param functionName Name to find.
		 * @return The function, or nullptr.
		 */
		[[nodiscard]] Function* FindFunction(std::string_view functionName) noexcept;
	};

	/**
	 * @brief Formats an assembly-like listing.
	 *
	 * @param module Module to list.
	 * @return One line per function, block and instruction.
	 */
	[[nodiscard]] std::string ToText(const Module& module);

	/**
	 * @brief Hash for ValueId keys.
	 */
	struct ValueIdHash
	{
		/**
		 * @brief Hashes an id.
		 *
		 * @param id Id to hash.
		 * @return The hash.
		 */
		[[nodiscard]] std::size_t operator()(const ValueId id) const noexcept
		{
			return std::hash<std::uint32_t>{}(id.value);
		}
	};

	/**
	 * @brief Hash for BlockId keys.
	 */
	struct BlockIdHash
	{
		/**
		 * @brief Hashes an id.
		 *
		 * @param id Id to hash.
		 * @return The hash.
		 */
		[[nodiscard]] std::size_t operator()(const BlockId id) const noexcept
		{
			return std::hash<std::uint32_t>{}(id.value);
		}
	};
} // namespace asmstudio::ir
