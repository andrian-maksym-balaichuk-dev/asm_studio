#include <asmstudio/text/AsmParse.h>

#include <gtest/gtest.h>

using namespace asmstudio;
using namespace asmstudio::text;

TEST(Parser, EmptyInput)
{
	// Given / When
	auto prog = ParseAsmRuntime("");

	// Then
	EXPECT_TRUE(prog.Ok());
	EXPECT_EQ(prog.InstructionCount(), 0U);
}

TEST(Parser, SingleRet)
{
	auto prog = ParseAsmRuntime("ret");
	EXPECT_TRUE(prog.Ok());
	EXPECT_EQ(prog.InstructionCount(), 1U);
}

TEST(Parser, ThreeInstructions)
{
	auto prog = ParseAsmRuntime("mov r0, 0\nadd r0, 1\nret");
	EXPECT_TRUE(prog.Ok());
	EXPECT_EQ(prog.InstructionCount(), 3U);
}

TEST(Parser, LabelCounted)
{
	auto prog = ParseAsmRuntime("loop:\n  jmp loop");
	EXPECT_TRUE(prog.Ok());
	EXPECT_EQ(prog.LabelCount(), 1U);
}

TEST(Parser, MultipleLabels)
{
	auto prog = ParseAsmRuntime("start:\n  mov r0, 0\nend:\n  ret");
	EXPECT_TRUE(prog.Ok());
	EXPECT_EQ(prog.LabelCount(), 2U);
}

TEST(Parser, CommentIgnored)
{
	auto prog = ParseAsmRuntime("; header comment\nmov r0, 0\nret");
	EXPECT_TRUE(prog.Ok());
	EXPECT_EQ(prog.InstructionCount(), 2U);
}

TEST(Parser, AllMnemonics)
{
	auto prog = ParseAsmRuntime(
	    "mov r0, 0\n"
	    "add r0, 1\n"
	    "sub r0, 1\n"
	    "mul r0, 2\n"
	    "div r0, 2\n"
	    "ret");
	EXPECT_TRUE(prog.Ok());
	EXPECT_EQ(prog.InstructionCount(), 6U);
}

TEST(Parser, JumpWithLabel)
{
	auto prog = ParseAsmRuntime("loop:\n  jmp loop");
	EXPECT_TRUE(prog.Ok());
}

TEST(Parser, ConditionalJumps)
{
	auto prog = ParseAsmRuntime(
	    "cmp r0, 10\n"
	    "jl done\n"
	    "done:\n"
	    "ret");
	EXPECT_TRUE(prog.Ok());
}

TEST(Parser, MissingOperandAfterCommaProducesDiagnostic)
{
	// Given / When
	const auto program = ParseAsmRuntime("mov r0,\nret");

	// Then
	EXPECT_FALSE(program.Ok());
	EXPECT_GT(program.DiagCount(), 0U);
}

TEST(Parser, MissingNewlineAfterInstructionProducesDiagnostic)
{
	const auto program = ParseAsmRuntime("mov r0, 0 ret");
	EXPECT_TRUE(program.DiagCount() > 0U);
}

TEST(Parser, UnexpectedTokenProducesDiagnostic)
{
	const auto program = ParseAsmRuntime("@");
	EXPECT_TRUE(program.DiagCount() > 0U);
}

TEST(Parser, ConstexprSingleRet)
{
	constexpr auto Prog = ParseAsm<"ret">();
	static_assert(Prog.Ok());
	static_assert(Prog.InstructionCount() == 1U);
	EXPECT_TRUE(Prog.Ok());
	EXPECT_EQ(Prog.InstructionCount(), 1U);
}

TEST(Parser, ConstexprThreeInstrs)
{
	constexpr auto Prog = ParseAsm<"mov r0, 0\nadd r0, 1\nret">();
	static_assert(Prog.Ok());
	static_assert(Prog.InstructionCount() == 3U);
	EXPECT_EQ(Prog.InstructionCount(), 3U);
}

TEST(Parser, ConstexprWithLabel)
{
	constexpr auto Prog = ParseAsm<"loop:\n  jmp loop">();
	static_assert(Prog.Ok());
	static_assert(Prog.LabelCount() == 1U);
	EXPECT_EQ(Prog.LabelCount(), 1U);
}

TEST(Parser, ParsedProgramHelpersTrackManualState)
{
	// Given
	ParsedProgram program{};

	// When
	program.AddInstruction("mov", "r0", "1", 4);
	program.AddLabel("loop", 0);
	program.AddDiagnostic("warning", 4, 1, false);
	program.AddDiagnostic("error", 5, 2, true);

	// Then
	EXPECT_EQ(program.InstructionCount(), 1U);
	EXPECT_EQ(program.LabelCount(), 1U);
	EXPECT_EQ(program.DiagCount(), 2U);
	EXPECT_FALSE(program.Ok());
}