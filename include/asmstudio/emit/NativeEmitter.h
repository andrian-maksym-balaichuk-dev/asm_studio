#pragma once

#include <asmstudio/ir/Module.h>

#include <cstdint>
#include <string>
#include <vector>

namespace asmstudio
{
	/**
	 * @brief Processor to write assembly for.
	 */
	enum class NativeArch : std::uint8_t
	{
		Arm64,
		X64,
	};

	/**
	 * @brief Where the allocator put one value.
	 */
	struct Location
	{
		ValueId value;
		std::string name;        /**< "r0" or, for a temporary, "v18" */
		std::string place;       /**< a machine register, or "spill N" for stack slot N */
		std::size_t conflicts{}; /**< values alive at the same time */
	};

	/**
	 * @brief A function written for one processor.
	 */
	struct NativeListing
	{
		/**
		 * Assembles with clang or gcc into `int asmstudio_run(int64_t* result)`. It returns 0 and sets *result,
		 * or returns 1 for division by zero, 2 for an empty pop, 3 for a bad address, 4 for a stack overflow.
		 * Unlike the simulator it has no step limit.
		 */
		std::string assembly;
		std::vector<Location> locations;
	};

	/**
	 * @brief Writes the "main" function of a module as standalone assembly, with registers allocated by graph coloring.
	 *
	 * @param module Module to translate; calls to other functions are not supported.
	 * @param arch Processor to target.
	 * @return The listing, empty without a "main" function.
	 */
	[[nodiscard]] NativeListing EmitNative(const ir::Module& module, NativeArch arch);
} // namespace asmstudio
