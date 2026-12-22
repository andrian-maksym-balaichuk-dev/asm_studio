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
    EXPECT_EQ(program.name(), "MyProg");
}

TEST(Program, StartsWithNoFunctions)
{
    // Given / When
    Program program("empty");

    // Then
    EXPECT_TRUE(program.functions().empty());
}

TEST(Program, CreateFunctionReturnsRef)
{
    // Given
    Program program("prog");

    // When
    Function& function = program.createFunction("main");

    // Then
    EXPECT_EQ(function.name(), "main");
    EXPECT_EQ(program.functions().size(), 1u);
}

TEST(Program, CreateMultipleFunctions)
{
    // Given
    Program program("prog");

    // When
    program.createFunction("init");
    program.createFunction("loop");
    program.createFunction("done");

    // Then
    EXPECT_EQ(program.functions().size(), 3u);
}

TEST(Program, BuildEmptyProgramFails)
{
    const Program program("prog");

    const auto module{ program.build() };

    ASSERT_FALSE(module.has_value());
    EXPECT_TRUE(module.error().hasErrors());
}

TEST(Program, BuildReturnsOneIrFunctionPerFunction)
{
    Program program("prog");
    program.createFunction("helper").ret();
    program.createFunction("main").ret();

    const auto module{ program.build() };

    ASSERT_TRUE(module.has_value());
    EXPECT_EQ(module->name, "prog");
    EXPECT_EQ(module->functions.size(), 2u);
    EXPECT_NE(module->findFunction("main"), nullptr);
}

TEST(Program, BuildCanBeRepeated)
{
    Program program("prog");
    program.createFunction("main").ret();

    EXPECT_TRUE(program.build().has_value());
    EXPECT_TRUE(program.build().has_value());
}

TEST(Function, NameRoundtrip)
{
    Function fn("compute");
    EXPECT_EQ(fn.name(), "compute");
}

TEST(Function, CreateIntVariable)
{
    Function fn("fn");
    Variable& v = fn.createInt("counter", 42);
    EXPECT_EQ(v.name(), "counter");
    EXPECT_EQ(std::get<int64_t>(v.initVariant()), 42);
    EXPECT_EQ(v.type(), DataType::Int32);
    EXPECT_EQ(fn.variables().size(), 1u);
}

TEST(Function, CreateInt64Variable)
{
    Function fn("fn");
    Variable& v = fn.createInt64("big", 1'000'000'000LL);
    EXPECT_EQ(v.type(), DataType::Int64);
    EXPECT_EQ(std::get<int64_t>(v.initVariant()), 1'000'000'000LL);
}

TEST(Function, CreateMultipleVariables)
{
    Function fn("fn");
    fn.createInt("a", 0);
    fn.createInt("b", 1);
    fn.createInt("c", 2);
    EXPECT_EQ(fn.variables().size(), 3u);
}

TEST(Function, CreateAllVariableKinds)
{
    Function function("fn");

    EXPECT_EQ(function.createInt8("i8", 1).type(), DataType::Int8);
    EXPECT_EQ(function.createInt16("i16", 2).type(), DataType::Int16);
    EXPECT_EQ(function.createUInt32("u32", 3).type(), DataType::UInt32);
    EXPECT_EQ(function.createUInt64("u64", 4).type(), DataType::UInt64);
    EXPECT_EQ(function.createFloat("f32", 1.5f).type(), DataType::Float32);
    EXPECT_EQ(function.createDouble("f64", 2.5).type(), DataType::Float64);
    EXPECT_EQ(function.createBool("flag", true).type(), DataType::Bool);
    EXPECT_EQ(function.createPtr("ptr", 0x10u).type(), DataType::Ptr);
    EXPECT_EQ(function.variables().size(), 8u);
}

TEST(Variable, BasicProperties)
{
    Variable v("x", DataType::Int32, InitValue{ int64_t(-7) });
    EXPECT_EQ(v.name(), "x");
    EXPECT_EQ(v.type(), DataType::Int32);
    EXPECT_EQ(std::get<int64_t>(v.initVariant()), -7);
}
