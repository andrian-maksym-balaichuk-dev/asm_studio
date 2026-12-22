#include <asmstudio/dsl/Expr.h>
#include <asmstudio/dsl/Function.h>
#include <asmstudio/dsl/Stmt.h>
#include <asmstudio/dsl/Variable.h>

#include <gtest/gtest.h>

using namespace asmstudio;

// ---------------------------------------------------------------------------
// Expr node construction
// ---------------------------------------------------------------------------

TEST(Expr, ConstInt)
{
	// Given / When
	auto e = Expr(int64_t(42));

	// Then
	EXPECT_TRUE(std::holds_alternative<ConstExpr>(e));
	auto& ce = std::get<ConstExpr>(e);
	EXPECT_EQ(std::get<int64_t>(ce.value), 42);
}

TEST(Expr, ConstDouble)
{
	auto e = Expr(3.14);
	EXPECT_TRUE(std::holds_alternative<ConstExpr>(e));
	EXPECT_DOUBLE_EQ(std::get<double>(std::get<ConstExpr>(e).value), 3.14);
}

TEST(Expr, ConstBool)
{
	auto e = Expr(true);
	EXPECT_TRUE(std::holds_alternative<ConstExpr>(e));
	EXPECT_TRUE(std::get<bool>(std::get<ConstExpr>(e).value));
}

TEST(Expr, ConstUInt64)
{
	auto e = Expr(uint64_t(99));
	EXPECT_TRUE(std::holds_alternative<ConstExpr>(e));
	EXPECT_EQ(std::get<uint64_t>(std::get<ConstExpr>(e).value), 99U);
}

TEST(Expr, VarRef)
{
	Variable v("x", DataType::Int32, InitValue{ int64_t(0) });
	auto e = Expr(v);
	EXPECT_TRUE(std::holds_alternative<VarExpr>(e));
	EXPECT_EQ(std::get<VarExpr>(e).variable.get().Name(), "x");
}

TEST(Expr, BinAdd)
{
	auto e = Add(Expr(int64_t(1)), Expr(int64_t(2)));
	EXPECT_TRUE(std::holds_alternative<std::shared_ptr<BinExpr>>(e));
	auto& be = *std::get<std::shared_ptr<BinExpr>>(e);
	EXPECT_EQ(be.op, BinOp::Add);
}

TEST(Expr, BinSub)
{
	auto e = Sub(Expr(int64_t(5)), Expr(int64_t(3)));
	auto& be = *std::get<std::shared_ptr<BinExpr>>(e);
	EXPECT_EQ(be.op, BinOp::Sub);
}

TEST(Expr, BinMul)
{
	auto e = Mul(Expr(int64_t(4)), Expr(int64_t(4)));
	auto& be = *std::get<std::shared_ptr<BinExpr>>(e);
	EXPECT_EQ(be.op, BinOp::Mul);
}

TEST(Expr, BinDiv)
{
	auto e = Div(Expr(int64_t(10)), Expr(int64_t(2)));
	auto& be = *std::get<std::shared_ptr<BinExpr>>(e);
	EXPECT_EQ(be.op, BinOp::Div);
}

TEST(Expr, BinMod)
{
	auto e = Mod(Expr(int64_t(10)), Expr(int64_t(3)));
	auto& be = *std::get<std::shared_ptr<BinExpr>>(e);
	EXPECT_EQ(be.op, BinOp::Mod);
}

TEST(Expr, UnaryNeg)
{
	auto e = Neg(Expr(int64_t(7)));
	EXPECT_TRUE(std::holds_alternative<std::shared_ptr<UnaryExpr>>(e));
	auto& ue = *std::get<std::shared_ptr<UnaryExpr>>(e);
	EXPECT_EQ(ue.op, UnaryOp::Neg);
}

TEST(Expr, UnaryBitNot)
{
	auto e = BitNot(Expr(int64_t(0xFF)));
	auto& ue = *std::get<std::shared_ptr<UnaryExpr>>(e);
	EXPECT_EQ(ue.op, UnaryOp::BitNot);
}

TEST(Expr, NestedBin)
{
	// Given / When: (1 + 2) * 3
	auto e = Mul(Add(Expr(int64_t(1)), Expr(int64_t(2))), Expr(int64_t(3)));

	// Then
	EXPECT_TRUE(std::holds_alternative<std::shared_ptr<BinExpr>>(e));
	auto& outer = *std::get<std::shared_ptr<BinExpr>>(e);
	EXPECT_EQ(outer.op, BinOp::Mul);
	EXPECT_TRUE(std::holds_alternative<std::shared_ptr<BinExpr>>(outer.leftOperand));
}

// ---------------------------------------------------------------------------
// Stmt / DSL tests
// ---------------------------------------------------------------------------

TEST(Stmt, AssignCollected)
{
	// Given
	Function fn("test");
	Variable& x = fn.CreateInt("x", 0);

	// When
	fn.Assign(x, Expr(int64_t(42)));

	// Then
	EXPECT_EQ(fn.Statements().size(), 1U);
	EXPECT_TRUE(std::holds_alternative<AssignStmt>(fn.Statements()[0].Node()));
}

TEST(Stmt, ReturnNoValue)
{
	Function fn("test");
	fn.Return();
	EXPECT_EQ(fn.Statements().size(), 1U);
	const auto& rs = std::get<ReturnStmt>(fn.Statements()[0].Node());
	EXPECT_FALSE(rs.value.has_value());
}

TEST(Stmt, ReturnWithValue)
{
	Function fn("test");
	fn.Return(Expr(int64_t(0)));
	const auto& rs = std::get<ReturnStmt>(fn.Statements()[0].Node());
	EXPECT_TRUE(rs.value.has_value());
}

TEST(Stmt, Call)
{
	Function fn("test");
	fn.Call("helper", { Expr(int64_t(1)) });
	const auto& cs = std::get<CallStmt>(fn.Statements()[0].Node());
	EXPECT_EQ(cs.callee, "helper");
	EXPECT_EQ(cs.arguments.size(), 1U);
}

TEST(Stmt, WhileLoop)
{
	Function fn("test");
	Variable& i = fn.CreateInt("i", 0);
	fn.WhileLoop(i < int64_t(10), [&] { fn.Assign(i, Add(Expr(i), Expr(int64_t(1)))); });
	EXPECT_EQ(fn.Statements().size(), 1U);
	const auto& ws = std::get<WhileStmt>(fn.Statements()[0].Node());
	EXPECT_EQ(ws.body.size(), 1U);
}

TEST(Stmt, IfStmt)
{
	Function fn("test");
	Variable& x = fn.CreateInt("x", 0);
	fn.If(x == int64_t(0), [&] { fn.Assign(x, Expr(int64_t(1))); });
	EXPECT_EQ(fn.Statements().size(), 1U);
	const auto& is = std::get<IfStmt>(fn.Statements()[0].Node());
	EXPECT_EQ(is.thenBody.size(), 1U);
	EXPECT_TRUE(is.elseBody.empty());
}

TEST(Stmt, IfElse)
{
	Function fn("test");
	Variable& x = fn.CreateInt("x", 5);
	fn.IfElse(x > int64_t(0), [&] { fn.Assign(x, Expr(int64_t(1))); }, [&] { fn.Assign(x, Expr(int64_t(-1))); });
	EXPECT_EQ(fn.Statements().size(), 1U);
	const auto& is = std::get<IfStmt>(fn.Statements()[0].Node());
	EXPECT_EQ(is.thenBody.size(), 1U);
	EXPECT_EQ(is.elseBody.size(), 1U);
}

TEST(Stmt, NestedWhile)
{
	Function fn("test");
	Variable& i = fn.CreateInt("i", 0);
	Variable& j = fn.CreateInt("j", 0);
	fn.WhileLoop(i < int64_t(3), [&] {
		fn.WhileLoop(j < int64_t(3), [&] { fn.Assign(j, Add(Expr(j), Expr(int64_t(1)))); });
		fn.Assign(i, Add(Expr(i), Expr(int64_t(1))));
	});
	EXPECT_EQ(fn.Statements().size(), 1U);
	const auto& outer = std::get<WhileStmt>(fn.Statements()[0].Node());
	EXPECT_EQ(outer.body.size(), 2U);
	EXPECT_TRUE(std::holds_alternative<WhileStmt>(outer.body[0].Node()));
}

TEST(Stmt, VariantAccessorsExposeMutableAndConstViews)
{
	// Given
	Stmt statement{ ReturnStmt{ std::nullopt } };
	EXPECT_TRUE(std::holds_alternative<ReturnStmt>(statement.Node()));

	// When
	std::get<ReturnStmt>(statement.Node()).value = Expr(int64_t(3));
	const Stmt& constStatement = statement;

	// Then
	ASSERT_TRUE(std::holds_alternative<ReturnStmt>(constStatement.Node()));
	EXPECT_TRUE(std::get<ReturnStmt>(constStatement.Node()).value.has_value());
}
