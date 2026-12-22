#pragma once

#include <asmstudio/ir/Module.h>

#include <cstdint>
#include <string>

namespace asmstudio
{
	enum class Arm64Platform : std::uint8_t
	{
		MacOs,   // Mach-O ABI: symbol prefix "_",  svc #0x80
		Linux,   // ELF ABI:    no symbol prefix,    svc #0
		Windows, // PE/COFF:    no symbol prefix (MinGW/Clang; MSVC has no inline asm on ARM64)
	};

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

	// Translates an IR function / module into a real ARM64 `asm volatile(...)` block
	// as a C++ source string ready to embed in generated code or print for inspection.
	[[nodiscard]] std::string EmitArm64AsmVolatile(const ir::Function& function, Arm64Platform platform = HostArm64Platform());
	[[nodiscard]] std::string EmitArm64AsmVolatile(const ir::Module& module, Arm64Platform platform = HostArm64Platform());

} // namespace asmstudio
