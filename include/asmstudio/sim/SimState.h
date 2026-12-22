#pragma once

#include <asmstudio/support/Types.h>

#include <cstddef>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace asmstudio
{
	/**
	 * @brief Value of a simulated register.
	 */
	using RegValue = std::variant<int64_t, std::uint64_t, double, bool>;

	/**
	 * @brief State of one active call.
	 */
	struct SimFrame
	{
		std::string functionName;
		std::vector<std::optional<RegValue>> values;
		std::size_t pc{};             /**< instruction index inside the current block */
		BlockId block{};              /**< current block ID */
		std::vector<BlockId> returns; /**< where each active local Call comes back to */
	};

	/**
	 * @brief Everything a snapshot restores.
	 */
	struct SimState
	{
		std::vector<SimFrame> callStack;
		std::vector<RegValue> stack;  /**< values pushed, oldest first */
		std::vector<RegValue> memory; /**< words stored so far; unwritten words are 0 */
	};
} // namespace asmstudio
