#pragma once

#include <asmstudio/ir/Module.h>

#include <string>

namespace asmstudio
{
	// Translates the control flow graph of an IR function / module into a Graphviz DOT format string for visualization.
	// The resulting DOT string can be rendered using Graphviz tools to visualize the structure of the control flow
	// graph, with nodes representing basic blocks and edges representing control flow between them.
	[[nodiscard]] std::string ToDot(const ir::Function& function);
	[[nodiscard]] std::string ToDot(const ir::Module& module);
} // namespace asmstudio
