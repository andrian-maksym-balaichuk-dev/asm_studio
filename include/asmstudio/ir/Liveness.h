#pragma once

#include <asmstudio/ir/Module.h>

#include <vector>

namespace asmstudio::ir
{
	/**
	 * @brief One flag per value, indexed by ValueId::value.
	 */
	using ValueSet = std::vector<bool>;

	/**
	 * @brief Finds the values that may still be read after each block.
	 *
	 * @param function Function to analyse.
	 * @return One set per block, in block order.
	 */
	[[nodiscard]] std::vector<ValueSet> LiveOut(const Function& function);

	/**
	 * @brief Moves a live set backwards over one instruction: its output dies, its inputs live.
	 *
	 * @param instr Instruction to step over.
	 * @param live Set after the instruction; holds the set before it on return.
	 */
	void StepBackward(const Instr& instr, ValueSet& live);
} // namespace asmstudio::ir
