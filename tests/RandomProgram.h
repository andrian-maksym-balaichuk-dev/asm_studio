#pragma once

#include <array>
#include <cstdint>
#include <format>
#include <string>

namespace asmstudio::testing
{
	// Straight-line arithmetic, forward branches and one counted loop, so every program ends.
	std::string RandomProgram(std::uint32_t& state)
	{
		const auto pick{ [&state](const int bound) {
			// A linear congruential generator: the high bits are the random ones.
			state = (state * 1664525U) + 1013904223U;
			return static_cast<int>((state >> 16U) % static_cast<unsigned>(bound));
		} };
		const auto reg{ [&pick] { return std::format("r{}", pick(4)); } };
		const auto operand{ [&] { return (pick(2) == 0) ? reg() : std::to_string(pick(7) - 3); } };

		std::string source{ "mov r15, 3\ntop:\n" };
		int labels{ 0 };
		for (int line{ 0 }, lines{ 4 + pick(16) }; line < lines; ++line)
		{
			constexpr std::array Operations{ "mov", "add", "sub", "mul", "div" };
			if (pick(5) == 0)
			{
				constexpr std::array Jumps{ "je", "jne", "jl", "jle", "jg", "jge", "jmp" };
				const std::string label{ std::format("l{}", labels++) };
				const std::string compare{ std::format("cmp {}, {}\n", operand(), operand()) };
				source += compare + std::format("{} {}\n", Jumps[static_cast<std::size_t>(pick(7))], label);
				source += std::format("{} {}, {}\n{}:\n", Operations[static_cast<std::size_t>(pick(5))], reg(), operand(), label);
				continue;
			}
			switch (pick(12))
			{
			case 0: source += "call mix\n"; break;
			case 1: source += std::format("push {}\n", operand()); break;
			case 2: source += std::format("pop {}\n", reg()); break;
			case 3: source += std::format("store {}, {}\n", pick(4), operand()); break;
			case 4: source += std::format("load {}, {}\n", reg(), pick(4)); break;
			default:
				source += std::format("{} {}, {}\n", Operations[static_cast<std::size_t>(pick(5))], reg(), operand());
				break;
			}
		}
		source += "sub r15, 1\ncmp r15, 0\njg top\nadd r0, r1\nadd r0, r2\nadd r0, r3\nret r0\nmix:\nadd r1, 2\npush "
		          "r2\nmov r2, r1\npop r3\nret\n";
		return source;
	}
} // namespace asmstudio::testing
