#pragma once

#include <asmstudio/engine/Session.h>
#include <cstdint>

#include <expected>
#include <iosfwd>
#include <span>
#include <string>
#include <string_view>

namespace asmstudio::cli
{
	enum class Command : std::uint8_t
	{
		Help,
		Run,
		Ir,
		Asm,
		Cfg,
		Explain,
	};

	struct Options
	{
		Command command{ Command::Help };
		std::string input;
		OptimizationLevel level{ OptimizationLevel::None };
		engine::Target target{ engine::Target::Pseudo };
		std::string function{ "main" };
		bool trace{};
	};

	constexpr int ExitOk{ 0 };
	constexpr int ExitFailure{ 1 };
	constexpr int ExitUsage{ 2 };

	[[nodiscard]] std::expected<Options, std::string> ParseOptions(std::span<const std::string_view> arguments);

	// Reads the input ("-" is `in`), runs the command and returns the exit code.
	[[nodiscard]] int Execute(const Options& options, std::istream& in, std::ostream& out, std::ostream& err);

	// The whole program: arguments without the executable name.
	[[nodiscard]] int Main(std::span<const std::string_view> arguments, std::istream& in, std::ostream& out, std::ostream& err);
} // namespace asmstudio::cli
