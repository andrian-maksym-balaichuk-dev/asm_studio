#include <asmstudio/sim/Simulator.h>
#include <asmstudio/text/Lowering.h>

#include <gtest/gtest.h>

#include <string>

using namespace asmstudio;

namespace
{
	std::int64_t RunText(const std::string_view source)
	{
		const auto module{ text::Lower(source) };
		EXPECT_TRUE(module.has_value()) << module.error().ToString();
		Simulator simulator{ *module };
		const auto result{ simulator.Run("main") };
		EXPECT_TRUE(result.has_value());
		return std::get<std::int64_t>(result->value());
	}

	std::string ErrorsOf(const std::string_view source)
	{
		const auto module{ text::Lower(source) };
		return module ? std::string{} : module.error().ToString();
	}
} // namespace

TEST(TextLowering, EmptyProgramReturnsZero)
{
	EXPECT_EQ(RunText(""), 0);
}

TEST(TextLowering, BareRetReturnsR0AndRetTakesAnOperand)
{
	EXPECT_EQ(RunText("mov r0, 7\nret"), 7);
	EXPECT_EQ(RunText("mov r3, 9\nret r3"), 9);
	EXPECT_EQ(RunText("ret -5"), -5);
}

TEST(TextLowering, ArithmeticUsesDestinationAndSource)
{
	EXPECT_EQ(RunText("mov r0, 20\nsub r0, 2\nmul r0, 3\ndiv r0, 9\nadd r0, r0"), 12);
}

TEST(TextLowering, LoopWithForwardAndBackwardJumps)
{
	EXPECT_EQ(RunText("loop:\n cmp r0, 10\n jge done\n add r1, r0\n add r0, 1\n jmp loop\ndone:\n ret r1"), 45);
}

TEST(TextLowering, EveryConditionalJump)
{
	const auto taken{ [](const std::string& jump, const std::string& left, const std::string& right) {
		return RunText("cmp " + left + ", " + right + "\n" + jump + " yes\nret 0\nyes:\nret 1");
	} };
	EXPECT_EQ(taken("je", "1", "1"), 1);
	EXPECT_EQ(taken("jne", "1", "1"), 0);
	EXPECT_EQ(taken("jl", "1", "2"), 1);
	EXPECT_EQ(taken("jle", "2", "2"), 1);
	EXPECT_EQ(taken("jg", "1", "2"), 0);
	EXPECT_EQ(taken("jge", "2", "2"), 1);
}

TEST(TextLowering, LabelAfterLastInstructionReturnsR0)
{
	EXPECT_EQ(RunText("mov r0, 4\njmp end\nend:"), 4);
}

TEST(TextLowering, SignedOverflowWraps)
{
	EXPECT_EQ(RunText("mov r0, 9223372036854775807\nadd r0, 1"), INT64_MIN);
	EXPECT_EQ(RunText("mov r0, -9223372036854775808\ndiv r0, -1"), INT64_MIN);
}

TEST(TextLowering, RejectsBadInputWithALineNumber)
{
	EXPECT_NE(ErrorsOf("mov r0, 0\njmp nowhere").find("error:2"), std::string::npos);
	EXPECT_NE(ErrorsOf("push").find("one operand"), std::string::npos);
	EXPECT_NE(ErrorsOf("pop 5").find("register"), std::string::npos);
	EXPECT_NE(ErrorsOf("mov r16, 1").find("register"), std::string::npos);
	EXPECT_NE(ErrorsOf("mov r0, 99999999999999999999").find("64-bit"), std::string::npos);
	EXPECT_NE(ErrorsOf("add r0").find("64-bit"), std::string::npos);
	EXPECT_NE(ErrorsOf("bogus r0, 1"), "");
	EXPECT_NE(ErrorsOf("a:\nret\na:\nret").find("error:3"), std::string::npos);
	EXPECT_NE(ErrorsOf("ret 1, 2").find("at most one"), std::string::npos);
}

TEST(TextLowering, RejectsMoreInstructionsThanTheLimit)
{
	std::string source{};
	for (int i{ 0 }; i < 2049; ++i) { source += "add r0, 1\n"; }
	EXPECT_NE(ErrorsOf(source).find("too many instructions"), std::string::npos);
}
