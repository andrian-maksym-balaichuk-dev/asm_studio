#include <asmstudio/dsl/Program.h>
#include <asmstudio/dsl/Variable.h>

#include <gtest/gtest.h>

#include <string>

using namespace asmstudio;

// ---------------------------------------------------------------------------
// Program lifecycle and build orchestration
// ---------------------------------------------------------------------------

TEST(Program, NameRoundtrip)
{
	// Given / When
	Program program("MyProg");

	// Then
	EXPECT_EQ(program.Name(), "MyProg");
}

TEST(Program, StartsWithNoFunctions)
{
	// Given / When
	Program program("empty");

	// Then
	EXPECT_TRUE(program.Functions().empty());
}

TEST(Program, CreateFunctionReturnsRef)
{
	// Given
	Program program("prog");

	// When
	Function& function = program.CreateFunction("main");

	// Then
	EXPECT_EQ(function.Name(), "main");
	EXPECT_EQ(program.Functions().size(), 1U);
}

TEST(Program, CreateMultipleFunctions)
{
	// Given
	Program program("prog");

	// When
	program.CreateFunction("init");
	program.CreateFunction("loop");
	program.CreateFunction("done");

	// Then
	EXPECT_EQ(program.Functions().size(), 3U);
}

TEST(Program, BuildEmptyProgramFails)
{
	const Program program("prog");

	const auto module{ program.Build() };

	ASSERT_FALSE(module.has_value());
	EXPECT_TRUE(module.error().HasErrors());
}

TEST(Program, BuildReturnsOneIrFunctionPerFunction)
{
	Program program("prog");
	program.CreateFunction("helper").Return();
	program.CreateFunction("main").Return();

	const auto module{ program.Build() };

	ASSERT_TRUE(module.has_value());
	EXPECT_EQ(module->name, "prog");
	EXPECT_EQ(module->functions.size(), 2U);
	EXPECT_NE(module->FindFunction("main"), nullptr);
}

TEST(Program, BuildCanBeRepeated)
{
	Program program("prog");
	program.CreateFunction("main").Return();

	EXPECT_TRUE(program.Build().has_value());
	EXPECT_TRUE(program.Build().has_value());
}

TEST(Function, NameRoundtrip)
{
	Function fn("compute");
	EXPECT_EQ(fn.Name(), "compute");
}

TEST(Function, CreateIntVariable)
{
	Function fn("fn");
	Variable& v = fn.CreateInt("counter", 42);
	EXPECT_EQ(v.Name(), "counter");
	EXPECT_EQ(std::get<int64_t>(v.InitVariant()), 42);
	EXPECT_EQ(v.Type(), DataType::Int32);
	EXPECT_EQ(fn.Variables().size(), 1U);
}

TEST(Function, CreateInt64Variable)
{
	Function fn("fn");
	Variable& v = fn.CreateInt64("big", 1'000'000'000LL);
	EXPECT_EQ(v.Type(), DataType::Int64);
	EXPECT_EQ(std::get<int64_t>(v.InitVariant()), 1'000'000'000LL);
}

TEST(Function, CreateMultipleVariables)
{
	Function fn("fn");
	fn.CreateInt("a", 0);
	fn.CreateInt("b", 1);
	fn.CreateInt("c", 2);
	EXPECT_EQ(fn.Variables().size(), 3U);
}

TEST(Function, CreateAllVariableKinds)
{
	Function function("fn");

	EXPECT_EQ(function.CreateInt8("i8", 1).Type(), DataType::Int8);
	EXPECT_EQ(function.CreateInt16("i16", 2).Type(), DataType::Int16);
	EXPECT_EQ(function.CreateUInt32("u32", 3).Type(), DataType::UInt32);
	EXPECT_EQ(function.CreateUInt64("u64", 4).Type(), DataType::UInt64);
	EXPECT_EQ(function.CreateFloat("f32", 1.5F).Type(), DataType::Float32);
	EXPECT_EQ(function.CreateDouble("f64", 2.5).Type(), DataType::Float64);
	EXPECT_EQ(function.CreateBool("flag", true).Type(), DataType::Bool);
	EXPECT_EQ(function.CreatePtr("ptr", 0x10U).Type(), DataType::Ptr);
	EXPECT_EQ(function.Variables().size(), 8U);
}

TEST(Variable, BasicProperties)
{
	Variable v("x", DataType::Int32, InitValue{ int64_t(-7) });
	EXPECT_EQ(v.Name(), "x");
	EXPECT_EQ(v.Type(), DataType::Int32);
	EXPECT_EQ(std::get<int64_t>(v.InitVariant()), -7);
}
