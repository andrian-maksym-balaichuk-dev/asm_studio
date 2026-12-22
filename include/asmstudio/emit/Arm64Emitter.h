#pragma once

#include <asmstudio/ir/Module.h>

#include <cstdint>
#include <string>

namespace asmstudio
{
	/**
	 * @brief ABI that decides symbol names and the system call instruction.
	 */
	enum class Arm64Platform : std::uint8_t
	{
		MacOs,   /**< Mach-O ABI: symbol prefix "_",  svc #0x80 */
		Linux,   /**< ELF ABI:    no symbol prefix,    svc #0 */
		Windows, /**< PE/COFF:    no symbol prefix (MinGW/Clang; MSVC has no inline asm on ARM64) */
	};

	/**
	 * @brief Gives the ABI of the machine that compiled this code.
	 *
	 * @return The platform; Linux under WebAssembly.
	 */
	[[nodiscard]] constexpr Arm64Platform HostArm64Platform() noexcept
	{
#ifdef __APPLE__
		return Arm64Platform::MacOs;
#elifdef _WIN32
		return Arm64Platform::Windows;
#else
		return Arm64Platform::Linux;
#endif
	}

	/**
	 * @brief Writes a function as a C++ `asm volatile` block.
	 *
	 * @param function Function to translate.
	 * @param platform Target ABI.
	 * @return C++ source text.
	 */
	[[nodiscard]] std::string EmitArm64AsmVolatile(const ir::Function& function, Arm64Platform platform = HostArm64Platform());
	/**
	 * @brief Writes every function as a C++ `asm volatile` block.
	 *
	 * @param module Module to translate.
	 * @param platform Target ABI.
	 * @return C++ source text.
	 */
	[[nodiscard]] std::string EmitArm64AsmVolatile(const ir::Module& module, Arm64Platform platform = HostArm64Platform());

} // namespace asmstudio
