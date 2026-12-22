#include <asmstudio/cli/Cli.h>

#include <asmstudio/cli/ConsoleRenderer.h>

#include <array>
#include <format>
#include <fstream>
#include <istream>
#include <iterator>
#include <optional>
#include <ostream>
#include <utility>

namespace asmstudio::cli
{
	namespace
	{
		constexpr std::size_t MaxSourceBytes{ 64 * 1024 };

		template <typename T, std::size_t N>
		[[nodiscard]] std::optional<T> Lookup(const std::array<std::pair<std::string_view, T>, N>& table,
		                                      const std::string_view name)
		{
			for (const auto& [key, value] : table)
			{
				if (key == name)
				{
					return value;
				}
			}
			return std::nullopt;
		}

		constexpr std::array<std::pair<std::string_view, Command>, 5> Commands{ {
			{ "run", Command::Run },
			{ "ir", Command::Ir },
			{ "asm", Command::Asm },
			{ "cfg", Command::Cfg },
			{ "explain", Command::Explain },
		} };
		constexpr std::array<std::pair<std::string_view, OptimizationLevel>, 3> Levels{ {
			{ "none", OptimizationLevel::None },
			{ "basic", OptimizationLevel::Basic },
			{ "aggressive", OptimizationLevel::Aggressive },
		} };
		constexpr std::array<std::pair<std::string_view, engine::Target>, 2> Targets{ {
			{ "pseudo", engine::Target::Pseudo },
			{ "arm64", engine::Target::Arm64 },
		} };

		[[nodiscard]] std::optional<std::string> ReadSource(const std::string& path, std::istream& in)
		{
			std::ifstream file{};
			if (path != "-")
			{
				file.open(path, std::ios::binary);
				if (!file)
				{
					return std::nullopt;
				}
			}
			std::istream& stream{ (path == "-") ? in : file };
			// One byte past the limit is enough to know the input is too large.
			std::string source(MaxSourceBytes + 1, '\0');
			stream.read(source.data(), static_cast<std::streamsize>(source.size()));
			source.resize(static_cast<std::size_t>(stream.gcount()));
			return source;
		}
	} // namespace

	std::expected<Options, std::string> ParseOptions(const std::span<const std::string_view> arguments)
	{
		Options options{};
		if (arguments.empty() || (arguments[0] == "--help") || (arguments[0] == "-h"))
		{
			return options;
		}

		const auto command{ Lookup(Commands, arguments[0]) };
		if (!command)
		{
			return std::unexpected(std::format("unknown command '{}'", arguments[0]));
		}
		options.command = *command;

		for (std::size_t i{ 1 }; i < arguments.size(); ++i)
		{
			const std::string_view argument{ arguments[i] };
			if (argument == "--trace")
			{
				options.trace = true;
				continue;
			}
			if (!argument.starts_with("--"))
			{
				if (!options.input.empty())
				{
					return std::unexpected(std::format("unexpected argument '{}'", argument));
				}
				options.input = argument;
				continue;
			}
			if ((i + 1) == arguments.size())
			{
				return std::unexpected(std::format("'{}' needs a value", argument));
			}
			const std::string_view value{ arguments[++i] };
			if (argument == "--function")
			{
				options.function = value;
			}
			else if (const auto level{ Lookup(Levels, value) }; (argument == "--opt") && level)
			{
				options.level = *level;
			}
			else if (const auto target{ Lookup(Targets, value) }; (argument == "--target") && target)
			{
				options.target = *target;
			}
			else
			{
				return std::unexpected(std::format("bad option '{} {}'", argument, value));
			}
		}

		if (options.input.empty())
		{
			return std::unexpected("no input file");
		}
		return options;
	}

	int Execute(const Options& options, std::istream& in, std::ostream& out, std::ostream& err)
	{
		if (options.command == Command::Help)
		{
			RenderUsage(out);
			return ExitOk;
		}

		const auto source{ ReadSource(options.input, in) };
		if (!source)
		{
			err << std::format("error: cannot read '{}'\n", options.input);
			return ExitFailure;
		}
		if (source->size() > MaxSourceBytes)
		{
			err << "error: input is larger than 64 KiB\n";
			return ExitFailure;
		}

		auto session{ engine::Session::FromText(*source) };
		if (!session)
		{
			RenderDiagnostics(err, session.error());
			return ExitFailure;
		}
		session->Optimize(options.level);

		switch (options.command)
		{
		case Command::Run:
		{
			const auto result{ session->Run(options.function) };
			if (!result)
			{
				err << std::format("error: {}\n", SimErrorName(result.error()));
				return ExitFailure;
			}
			RenderRun(out, *result, options.trace);
			break;
		}
		case Command::Ir: out << session->IrText(); break;
		case Command::Asm: out << session->Assembly(options.target); break;
		case Command::Cfg: out << session->CfgDot(); break;
		case Command::Explain: out << session->Explain(); break;
		case Command::Help: break;
		}
		return ExitOk;
	}

	int Main(const std::span<const std::string_view> arguments, std::istream& in, std::ostream& out, std::ostream& err)
	{
		const auto options{ ParseOptions(arguments) };
		if (!options)
		{
			err << std::format("error: {}\n", options.error());
			RenderUsage(err);
			return ExitUsage;
		}
		return Execute(*options, in, out, err);
	}
} // namespace asmstudio::cli
