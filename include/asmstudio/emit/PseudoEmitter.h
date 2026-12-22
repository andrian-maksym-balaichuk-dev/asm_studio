#pragma once

#include <asmstudio/ir/Module.h>

#include <string>

namespace asmstudio
{
// Translates an IR function / module into a human-readable pseudo-assembly listing as a string.
// This is intended for debugging and educational purposes, not for actual code generation.
[[nodiscard]] std::string emitPseudoAsm(const ir::Function& function);
[[nodiscard]] std::string emitPseudoAsm(const ir::Module& module);
} // namespace asmstudio
