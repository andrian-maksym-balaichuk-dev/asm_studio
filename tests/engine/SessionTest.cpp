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
