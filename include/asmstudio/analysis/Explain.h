#pragma once

#include <asmstudio/ir/Module.h>

#include <string>

namespace asmstudio
{
// Generates a human-readable explanation of the IR function / module as a string.
// This is intended for debugging and educational purposes, not for actual code generation.
[[nodiscard]] std::string explain(const ir::Function& function);
[[nodiscard]] std::string explain(const ir::Module& module);
} // namespace asmstudio
