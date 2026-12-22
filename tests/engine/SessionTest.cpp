#include <asmstudio/dsl/Program.h>
#include <asmstudio/engine/Session.h>

#include <gtest/gtest.h>

#include <string>

using namespace asmstudio;

namespace
{
	constexpr std::string_view SumLoop{ "loop:\n cmp r0, 10\n jge done\n add r1, r0\n add r0, 1\n jmp loop\ndone:\n "
		                                "ret r1" };
}

TEST(Session, ResultIsTheSameAtEveryOptimizationLevel)
{
	for (const auto level : { OptimizationLevel::None, OptimizationLevel::Basic, OptimizationLevel::Aggressive })
	{
		auto session{ engine::Session::FromText(SumLoop) };
		ASSERT_TRUE(session.has_value());
		session->Optimize(level);

		const auto result{ session->Run("main") };

		ASSERT_TRUE(result.has_value());
		EXPECT_EQ(engine::ValueText(result->value), "45");
		EXPECT_FALSE(result->trace.empty());
	}
}

TEST(Session, ProducesEveryView)
{
	const auto session{ engine::Session::FromText(SumLoop) };
	ASSERT_TRUE(session.has_value());

	EXPECT_NE(session->IrText().find("fn main:"), std::string::npos);
	EXPECT_NE(session->Assembly(engine::Target::Pseudo), "");
	EXPECT_NE(session->Assembly(engine::Target::Arm64), "");
	EXPECT_NE(session->CfgDot().find("digraph"), std::string::npos);
	EXPECT_NE(session->Explain().find("main"), std::string::npos);
}

TEST(Session, ReportsRunErrors)
{
	const auto endless{ engine::Session::FromText("a:\n jmp a") };
	ASSERT_TRUE(endless.has_value());
	EXPECT_EQ(endless->Run("main").error(), SimError::MaxStepsExceeded);
	EXPECT_EQ(endless->Run("missing").error(), SimError::UnknownFunction);

	const auto byZero{ engine::Session::FromText("div r0, 0") };
	ASSERT_TRUE(byZero.has_value());
	EXPECT_EQ(byZero->Run("main").error(), SimError::DivisionByZero);
}

// Regression: the initial value was dropped when the first statement read the variable it assigned.
TEST(Session, FirstAssignmentCanReadTheVariableItWrites)
{
	Program program{ "p" };
	Function& main{ program.CreateFunction("main") };
	Variable& total{ main.CreateInt64("total", 2) };
	main.Assign(total, Add(Expr(total), Expr(std::int64_t{ 40 })));
	main.Return(Expr(total));
	auto module{ program.Build() };
	ASSERT_TRUE(module.has_value());

	for (const auto level : { OptimizationLevel::None, OptimizationLevel::Aggressive })
	{
		engine::Session session{ *module };
		session.Optimize(level);
		const auto result{ session.Run("main") };
		ASSERT_TRUE(result.has_value());
		EXPECT_EQ(engine::ValueText(result->value), "42");
	}
}

TEST(SessionDebug, RecordsOneStepPerExecutedLine)
{
	const auto session{ engine::Session::FromText("mov r0, 1\n\nadd r0, 2\nret r0\n") };
	ASSERT_TRUE(session.has_value());

	const engine::DebugTrace trace{ session->Debug("main") };

	ASSERT_EQ(trace.steps.size(), 3U);
	EXPECT_EQ(trace.registers, std::vector<std::string>{ "r0" });
	EXPECT_EQ(trace.steps[1].line, 3U);
	ASSERT_EQ(trace.steps[1].writes.size(), 1U);
	EXPECT_EQ(trace.steps[1].writes[0].value, "3");
	EXPECT_EQ(trace.result, "3");
	EXPECT_FALSE(trace.error.has_value());
}

TEST(SessionDebug, KeepsTheTraceWhenARunFails)
{
	const auto session{ engine::Session::FromText("mov r1, 0\nmov r0, 8\ndiv r0, r1\nret\n") };
	ASSERT_TRUE(session.has_value());

	const engine::DebugTrace trace{ session->Debug("main") };

	EXPECT_EQ(trace.error, "division by zero");
	ASSERT_EQ(trace.steps.size(), 3U);
	EXPECT_EQ(trace.steps.back().line, 3U);
}

TEST(SessionDebug, StopsAnEndlessLoop)
{
	const auto session{ engine::Session::FromText("a:\n jmp a\n") };
	ASSERT_TRUE(session.has_value());

	const engine::DebugTrace trace{ session->Debug("main") };

	EXPECT_EQ(trace.error, "max steps exceeded");
	EXPECT_FALSE(trace.result.has_value());
	EXPECT_GT(trace.steps.size(), 1000U);
	EXPECT_EQ(trace.steps.back().line, 2U);
}

TEST(SessionStages, EveryStageChangesTheListing)
{
	const auto session{ engine::Session::FromText(SumLoop) };
	ASSERT_TRUE(session.has_value());

	const auto stages{ session->Stages(OptimizationLevel::Aggressive) };

	ASSERT_GT(stages.size(), 1U);
	EXPECT_TRUE(stages.front().pass.empty());
	EXPECT_LT(stages.back().instructions, stages.front().instructions);
	for (std::size_t i{ 1 }; i < stages.size(); ++i) { EXPECT_NE(stages[i].ir, stages[i - 1].ir); }
}

namespace
{
	std::string Result(const std::string_view source)
	{
		const auto session{ engine::Session::FromText(source) };
		if (!session)
		{
			return session.error().ToString();
		}
		const auto run{ session->Run("main") };
		return run ? engine::ValueText(run->value) : std::string{ SimErrorName(run.error()) };
	}
} // namespace

TEST(SessionMemory, CallsShareRegistersAndReturn)
{
	EXPECT_EQ(Result("mov r1, 5\ncall twice\nadd r0, 1\nret\ntwice:\nmov r0, r1\nadd r0, r1\nret\n"), "11");
	EXPECT_EQ(Result("call f\nadd r0, 1\nret\nf:\nret 41\n"), "42");
}

TEST(SessionMemory, StackAndMemoryKeepValues)
{
	EXPECT_EQ(Result("push 3\npush 4\npop r1\npop r2\nsub r1, r2\nret r1\n"), "1");
	EXPECT_EQ(Result("store 1023, 7\nload r1, 1023\nload r2, 0\nadd r1, r2\nret r1\n"), "7");
}

TEST(SessionMemory, ReportsBadAccess)
{
	EXPECT_EQ(Result("pop r0\n"), "pop from an empty stack");
	EXPECT_EQ(Result("load r0, 1024\n"), "address out of bounds");
	EXPECT_EQ(Result("store -1, 0\n"), "address out of bounds");
	EXPECT_EQ(Result("a:\ncall a\n"), "stack overflow");
	EXPECT_EQ(Result("a:\npush 1\njmp a\n"), "stack overflow");
}

TEST(SessionMemory, DebugShowsStackAndMemory)
{
	const auto session{ engine::Session::FromText("push 9\nstore 2, 5\ncall f\nret\nf:\nret 1\n") };
	ASSERT_TRUE(session.has_value());

	const engine::DebugTrace trace{ session->Debug("main") };

	ASSERT_GE(trace.steps.size(), 2U);
	EXPECT_EQ(trace.steps[0].stack, std::vector<std::string>{ "9" });
	ASSERT_EQ(trace.steps[1].memory.size(), 1U);
	EXPECT_EQ(trace.steps[1].memory[0].index, 2U);
	EXPECT_EQ(trace.result, "1");
}
