#include <asmstudio/engine/Session.h>
#include <asmstudio/lang/Compiler.h>

#include <gtest/gtest.h>

#include <string>

using namespace asmstudio;

namespace
{
	std::string Result(const std::string_view source, const OptimizationLevel level = OptimizationLevel::None)
	{
		auto session{ engine::Session::FromText(source) };
		if (!session)
		{
			return session.error().ToString();
		}
		session->Optimize(level);
		const auto run{ session->Run("main") };
		return run ? engine::ValueText(run->value) : std::string{ SimErrorName(run.error()) };
	}

	std::string In(const std::string_view body)
	{
		return std::string{ "fn main() {\n" } + std::string{ body } + "\n}";
	}
} // namespace

TEST(Lang, EvaluatesExpressionsWithPrecedence)
{
	EXPECT_EQ(Result(In("return 2 + 3 * 4 - 10 / 3;")), "11");
	EXPECT_EQ(Result(In("return (2 + 3) * -4;")), "-20");
	EXPECT_EQ(Result(In("return 17 % 5;")), "2");
}

TEST(Lang, RunsLoopsBranchesAndArrays)
{
	constexpr std::string_view Source{ R"(// sum of the even squares below 10
fn main() {
  let i = 0;
  while (i < 10) { mem[i] = i * i; i = i + 1; }
  let sum = 0;
  i = 0;
  while (i < 10) {
    if (mem[i] % 2 == 0) { sum = sum + mem[i]; } else if (i > 100) { sum = -1; }
    i = i + 1;
  }
  return sum;
})" };
	for (const auto level : { OptimizationLevel::None, OptimizationLevel::Aggressive })
	{
		EXPECT_EQ(Result(Source, level), "120");
	}
}

TEST(Lang, SupportsRecursionAndSeveralArguments)
{
	constexpr std::string_view Source{ R"(fn power(base, exponent) {
  if (exponent == 0) { return 1; }
  return base * power(base, exponent - 1);
}
fn fib(n) { if (n < 2) { return n; } return fib(n - 1) + fib(n - 2); }
fn main() { let x = power(3, 4); return x + fib(10) - power(2, fib(3)); })" };
	EXPECT_EQ(Result(Source), "132");
}

TEST(Lang, ReportsTheSourceLine)
{
	EXPECT_NE(Result("fn main() {\n  return y;\n}").find("error:2:10: unknown variable 'y'"), std::string::npos);
	EXPECT_NE(Result(In("return f(1);")).find("unknown function"), std::string::npos);
	EXPECT_NE(Result("fn f(a) { return a; }\nfn main() { return f(); }").find("takes 1"), std::string::npos);
	EXPECT_NE(Result("fn f() { return 1; }").find("no fn main"), std::string::npos);
	EXPECT_NE(Result("fn main() {").find("before the end"), std::string::npos);
	EXPECT_NE(Result(In("return " + std::string(500, '(') + "1")).find("too deeply"), std::string::npos);
}

TEST(Lang, DebugStepsThroughSourceLines)
{
	const auto session{ engine::Session::FromText("fn main() {\n  let a = 1;\n  return a / 0;\n}") };
	ASSERT_TRUE(session.has_value());

	const engine::DebugTrace trace{ session->Debug("main") };

	EXPECT_EQ(trace.error, "division by zero");
	ASSERT_FALSE(trace.steps.empty());
	EXPECT_EQ(trace.steps.back().line, 3U);
	EXPECT_FALSE(session->GeneratedAssembly().empty());
}

TEST(Lang, TellsProgramsFromAssembly)
{
	EXPECT_TRUE(lang::IsProgram("// note\n\n  fn main() {}"));
	EXPECT_FALSE(lang::IsProgram("fn:\n ret"));
	EXPECT_FALSE(lang::IsProgram("; fn x\nret"));
	EXPECT_FALSE(lang::IsProgram(""));
}

TEST(Lang, LimitErrorsPointIntoTheSource)
{
	std::string body{ "let x = 0;\n" };
	for (int i{ 0 }; i < 140; ++i) { body += "if (x == 0) { x = 1; }\n"; }
	const auto session{ engine::Session::FromText(In(body + "return x;")) };
	ASSERT_FALSE(session.has_value());

	for (const Diagnostic& found : session.error().All()) { EXPECT_LE(found.range.line, 144U) << found.message; }
}
