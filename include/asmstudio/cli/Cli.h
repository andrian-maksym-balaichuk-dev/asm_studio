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
	/**
	 * @brief Subcommand of the command line.
	 */
	enum class Command : std::uint8_t
	{
		Help,
		Run,
		Ir,
		Asm,
		Cfg,
		Explain,
	};

	/**
	 * @brief Parsed command line. input "-" means standard input.
	 */
	struct Options
	{
		Command command{ Command::Help };
		std::string input;
		OptimizationLevel level{ OptimizationLevel::None };
		engine::Target target{ engine::Target::Pseudo };
		std::string function{ "main" };
		bool trace{};
	};

	/**
	 * @brief Exit code of success.
	 */
	constexpr int ExitOk{ 0 };
	/**
	 * @brief Exit code of an input or run error.
	 */
	constexpr int ExitFailure{ 1 };
	/**
	 * @brief Exit code of a wrong command line.
	 */
	constexpr int ExitUsage{ 2 };

	/**
	 * @brief Parses the command line without reading any file.
	 *
	 * @param arguments Arguments without the executable name.
	 * @return The options, or a message saying what is wrong.
	 */
	[[nodiscard]] std::expected<Options, std::string> ParseOptions(std::span<const std::string_view> arguments);

	/**
	 * @brief Loads the input and runs the command.
	 *
	 * @param options Parsed options.
	 * @param in Read when the input is "-".
	 * @param out Receives the result.
	 * @param err Receives errors.
	 * @return An exit code.
	 */
	[[nodiscard]] int Execute(const Options& options, std::istream& in, std::ostream& out, std::ostream& err);

	/**
	 * @brief Parses the arguments, then executes them.
	 *
	 * @param arguments Arguments without the executable name.
	 * @param in Standard input.
	 * @param out Standard output.
	 * @param err Standard error.
	 * @return An exit code.
	 */
	[[nodiscard]] int Main(std::span<const std::string_view> arguments, std::istream& in, std::ostream& out, std::ostream& err);
} // namespace asmstudio::cli
