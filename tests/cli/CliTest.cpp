#include <asmstudio/cli/Cli.h>

#include <gtest/gtest.h>

#include <sstream>
#include <string>
#include <vector>

using namespace asmstudio;

namespace
{
	struct Outcome
	{
		int code{};
		std::string out;
		std::string err;
	};

	Outcome Invoke(const std::vector<std::string_view>& arguments, const std::string& input = {})
	{
		std::istringstream in{ input };
		std::ostringstream out{};
		std::ostringstream err{};
		const int code{ cli::Main(arguments, in, out, err) };
		return { code, out.str(), err.str() };
	}
} // namespace

TEST(Cli, NoArgumentsPrintsUsage)
{
	const auto outcome{ Invoke({}) };
	EXPECT_EQ(outcome.code, cli::ExitOk);
	EXPECT_NE(outcome.out.find("usage:"), std::string::npos);
}

TEST(Cli, RunsSourceFromStandardInput)
{
	const auto outcome{ Invoke({ "run", "-", "--opt", "aggressive" }, "mov r0, 6\nmul r0, 7") };
	EXPECT_EQ(outcome.code, cli::ExitOk);
	EXPECT_EQ(outcome.out, "42\n");
}

TEST(Cli, TraceListsSteps)
{
	const auto outcome{ Invoke({ "run", "-", "--trace" }, "ret 1") };
	EXPECT_NE(outcome.out.find("fn=main"), std::string::npos);
}

TEST(Cli, UsageErrorsExitWithTwo)
{
	EXPECT_EQ(Invoke({ "frobnicate" }).code, cli::ExitUsage);
	EXPECT_EQ(Invoke({ "run" }).code, cli::ExitUsage);
	EXPECT_EQ(Invoke({ "run", "-", "--opt" }).code, cli::ExitUsage);
	EXPECT_EQ(Invoke({ "run", "-", "--opt", "max" }).code, cli::ExitUsage);
	EXPECT_EQ(Invoke({ "run", "a", "b" }).code, cli::ExitUsage);
}

TEST(Cli, InputErrorsExitWithOne)
{
	EXPECT_EQ(Invoke({ "run", "/nonexistent/file.asm" }).code, cli::ExitFailure);
	EXPECT_EQ(Invoke({ "run", "-" }, "jmp nowhere").code, cli::ExitFailure);
	EXPECT_EQ(Invoke({ "run", "-" }, std::string(70'000, ' ')).code, cli::ExitFailure);
}
