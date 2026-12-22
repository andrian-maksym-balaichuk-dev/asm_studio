#include <asmstudio/support/Types.h>

#include <gtest/gtest.h>

#include <type_traits>
#include <vector>

using namespace asmstudio;

// ---------------------------------------------------------------------------
// Identifier wrappers
// ---------------------------------------------------------------------------

TEST(Types, RegisterIdentifiersCompareByValue)
{
	// Given
	const RegisterId first{ 1 };
	const RegisterId second{ 2 };
	const RegisterId sameAsFirst{ 1 };

	// Then
	EXPECT_EQ(first, sameAsFirst);
	EXPECT_NE(first, second);
	EXPECT_LT(first, second);
}

TEST(Types, BlockIdentifiersCompareByValue)
{
	const BlockId entry{ 0 };
	const BlockId body{ 1 };

	EXPECT_EQ(entry, BlockId{ 0 });
	EXPECT_NE(entry, body);
	EXPECT_LT(entry, body);
}

TEST(Types, ValueIdentifiersCompareByValue)
{
	const ValueId leftValue{ 4 };
	const ValueId rightValue{ 9 };

	EXPECT_EQ(leftValue, ValueId{ 4 });
	EXPECT_NE(leftValue, rightValue);
	EXPECT_LT(leftValue, rightValue);
}

TEST(Types, InstructionIdentifiersCompareByValue)
{
	const InstrId leftInstruction{ 7 };
	const InstrId rightInstruction{ 8 };

	EXPECT_EQ(leftInstruction, InstrId{ 7 });
	EXPECT_NE(leftInstruction, rightInstruction);
	EXPECT_LT(leftInstruction, rightInstruction);
}

TEST(Types, IntegerTypeClassificationMatchesDefinitions)
{
	// Given
	const std::vector<DataType> integerTypes{
		DataType::Int8,   DataType::Int16,  DataType::Int32,  DataType::Int64, DataType::UInt8,
		DataType::UInt16, DataType::UInt32, DataType::UInt64, DataType::Bool,  DataType::Ptr,
	};

	// Then
	for (const DataType dataType : integerTypes) { EXPECT_TRUE(IsIntegerType(dataType)); }

	EXPECT_FALSE(IsIntegerType(DataType::Float32));
	EXPECT_FALSE(IsIntegerType(DataType::Float64));
	EXPECT_FALSE(IsIntegerType(DataType::Void));
}

TEST(Types, FloatTypeClassificationMatchesDefinitions)
{
	EXPECT_TRUE(IsFloatType(DataType::Float32));
	EXPECT_TRUE(IsFloatType(DataType::Float64));

	EXPECT_FALSE(IsFloatType(DataType::Int32));
	EXPECT_FALSE(IsFloatType(DataType::Bool));
	EXPECT_FALSE(IsFloatType(DataType::Void));
}

TEST(Types, SignedTypeClassificationMatchesDefinitions)
{
	EXPECT_TRUE(IsSignedType(DataType::Int8));
	EXPECT_TRUE(IsSignedType(DataType::Int16));
	EXPECT_TRUE(IsSignedType(DataType::Int32));
	EXPECT_TRUE(IsSignedType(DataType::Int64));

	EXPECT_FALSE(IsSignedType(DataType::UInt32));
	EXPECT_FALSE(IsSignedType(DataType::Float64));
	EXPECT_FALSE(IsSignedType(DataType::Bool));
	EXPECT_FALSE(IsSignedType(DataType::Ptr));
}

TEST(Types, DataTypeNamesCoverAllPublicDataTypes)
{
	// Then
	EXPECT_EQ(DataTypeName(DataType::Int8), "i8");
	EXPECT_EQ(DataTypeName(DataType::Int16), "i16");
	EXPECT_EQ(DataTypeName(DataType::Int32), "i32");
	EXPECT_EQ(DataTypeName(DataType::Int64), "i64");
	EXPECT_EQ(DataTypeName(DataType::UInt8), "u8");
	EXPECT_EQ(DataTypeName(DataType::UInt16), "u16");
	EXPECT_EQ(DataTypeName(DataType::UInt32), "u32");
	EXPECT_EQ(DataTypeName(DataType::UInt64), "u64");
	EXPECT_EQ(DataTypeName(DataType::Float32), "f32");
	EXPECT_EQ(DataTypeName(DataType::Float64), "f64");
	EXPECT_EQ(DataTypeName(DataType::Bool), "bool");
	EXPECT_EQ(DataTypeName(DataType::Ptr), "ptr");
	EXPECT_EQ(DataTypeName(DataType::Void), "void");
}

TEST(Types, ComparisonNamesCoverAllKinds)
{
	EXPECT_EQ(CmpKindName(CmpKind::Lt), "lt");
	EXPECT_EQ(CmpKindName(CmpKind::Le), "le");
	EXPECT_EQ(CmpKindName(CmpKind::Eq), "eq");
	EXPECT_EQ(CmpKindName(CmpKind::Ne), "ne");
	EXPECT_EQ(CmpKindName(CmpKind::Ge), "ge");
	EXPECT_EQ(CmpKindName(CmpKind::Gt), "gt");
}

TEST(Types, BinaryOperatorNamesCoverAllKinds)
{
	EXPECT_EQ(BinOpName(BinOp::Add), "add");
	EXPECT_EQ(BinOpName(BinOp::Sub), "sub");
	EXPECT_EQ(BinOpName(BinOp::Mul), "mul");
	EXPECT_EQ(BinOpName(BinOp::Div), "div");
	EXPECT_EQ(BinOpName(BinOp::Mod), "mod");
	EXPECT_EQ(BinOpName(BinOp::And), "and");
	EXPECT_EQ(BinOpName(BinOp::Or), "or");
	EXPECT_EQ(BinOpName(BinOp::Xor), "xor");
	EXPECT_EQ(BinOpName(BinOp::Shl), "shl");
	EXPECT_EQ(BinOpName(BinOp::Shr), "shr");
}

TEST(Types, OptimizationLevelsRemainDistinct)
{
	EXPECT_NE(OptimizationLevel::None, OptimizationLevel::Basic);
	EXPECT_NE(OptimizationLevel::Basic, OptimizationLevel::Aggressive);
	EXPECT_NE(OptimizationLevel::Aggressive, OptimizationLevel::Experimental);
}
