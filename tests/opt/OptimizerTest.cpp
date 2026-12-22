#include <asmstudio/engine/Session.h>
#include <asmstudio/ir/Module.h>
#include <asmstudio/opt/Optimizer.h>

#include "../RandomProgram.h"

#include <gtest/gtest.h>

#include <format>
#include <string>

using namespace asmstudio;

static ir::Function MakeSimpleFn(std::string_view name)
{
	ir::Function fn;
	fn.name = std::string(name);
	fn.blocks.push_back(ir::Block{ "entry", BlockId{ 0 }, {} });
	return fn;
}

static ValueId AddValue(ir::Function& fn, DataType type, std::optional<ir::Constant> constant = std::nullopt)
{
	ValueId id{ static_cast<uint32_t>(fn.values.size()) };
	fn.values.push_back({ type, constant });
	return id;
}

static void AddInstr(ir::Function& fn, std::size_t blkIdx, ir::Instr instr)
{
	fn.blocks[blkIdx].instrs.push_back(std::move(instr));
}

TEST(Optimizer, ConstFoldAdd)
{
	// Given
	ir::Function fn = MakeSimpleFn("cf_add");

	// v0 = const 3, v1 = const 4, v2 = add v0, v1
	ValueId v0 = AddValue(fn, DataType::Int64, ir::Constant{ int64_t(3) });
	ValueId v1 = AddValue(fn, DataType::Int64, ir::Constant{ int64_t(4) });
	ValueId v2 = AddValue(fn, DataType::Int64);

	ir::Instr c0;
	c0.op = ir::Op::Const;
	c0.output = v0;
	c0.constVal = ir::Constant{ int64_t(3) };
	ir::Instr c1;
	c1.op = ir::Op::Const;
	c1.output = v1;
	c1.constVal = ir::Constant{ int64_t(4) };
	ir::Instr add;
	add.op = ir::Op::Add;
	add.inputs = { v0, v1 };
	add.output = v2;

	AddInstr(fn, 0, c0);
	AddInstr(fn, 0, c1);
	AddInstr(fn, 0, add);

	// When
	ConstantFolding cf;
	bool changed = cf.Run(fn);

	// Then
	EXPECT_TRUE(changed);
	EXPECT_TRUE(fn.values[v2.value].constant.has_value());
	EXPECT_EQ(std::get<int64_t>(*fn.values[v2.value].constant), 7);
}

TEST(Optimizer, ConstFoldNoDivByZero)
{
	ir::Function fn = MakeSimpleFn("cf_div0");

	ValueId v0 = AddValue(fn, DataType::Int64, ir::Constant{ int64_t(10) });
	ValueId v1 = AddValue(fn, DataType::Int64, ir::Constant{ int64_t(0) });
	ValueId v2 = AddValue(fn, DataType::Int64);

	ir::Instr c0;
	c0.op = ir::Op::Const;
	c0.output = v0;
	c0.constVal = ir::Constant{ int64_t(10) };
	ir::Instr c1;
	c1.op = ir::Op::Const;
	c1.output = v1;
	c1.constVal = ir::Constant{ int64_t(0) };
	ir::Instr dv;
	dv.op = ir::Op::Div;
	dv.inputs = { v0, v1 };
	dv.output = v2;

	AddInstr(fn, 0, c0);
	AddInstr(fn, 0, c1);
	AddInstr(fn, 0, dv);

	ConstantFolding cf;
	bool changed = cf.Run(fn);
	// Div by zero should NOT be folded.
	EXPECT_FALSE(changed);
}

TEST(Optimizer, ConstFoldComparisonAndBitwiseOps)
{
	ir::Function fn = MakeSimpleFn("cf_cmp");

	ValueId leftValue = AddValue(fn, DataType::Int64, ir::Constant{ int64_t(6) });
	ValueId rightValue = AddValue(fn, DataType::Int64, ir::Constant{ int64_t(3) });
	ValueId cmpValue = AddValue(fn, DataType::Bool);
	ValueId orValue = AddValue(fn, DataType::Int64);

	AddInstr(fn, 0, ir::Instr{ ir::Op::Cmp, { leftValue, rightValue }, cmpValue, {}, {}, {}, CmpKind::Ge, {} });
	AddInstr(fn, 0, ir::Instr{ ir::Op::Or, { leftValue, rightValue }, orValue, {}, {}, {}, {}, {} });

	ConstantFolding cf;
	const bool changed = cf.Run(fn);
	EXPECT_TRUE(changed);
	EXPECT_TRUE(std::get<bool>(*fn.values[cmpValue.value].constant));
	EXPECT_EQ(std::get<int64_t>(*fn.values[orValue.value].constant), 7);
}

TEST(Optimizer, DCERemovesUnused)
{
	ir::Function fn = MakeSimpleFn("dce");

	// v0 = const 1 — never used
	// ret
	ValueId v0 = AddValue(fn, DataType::Int64, ir::Constant{ int64_t(1) });

	ir::Instr c0;
	c0.op = ir::Op::Const;
	c0.output = v0;
	c0.constVal = ir::Constant{ int64_t(1) };
	ir::Instr ret;
	ret.op = ir::Op::Ret;

	AddInstr(fn, 0, c0);
	AddInstr(fn, 0, ret);

	auto before = fn.blocks[0].instrs.size();
	DeadCodeElim dce;
	bool changed = dce.Run(fn);
	EXPECT_TRUE(changed);
	EXPECT_LT(fn.blocks[0].instrs.size(), before);
}

TEST(Optimizer, DCEKeepsUsedValue)
{
	ir::Function fn = MakeSimpleFn("dce_keep");

	ValueId v0 = AddValue(fn, DataType::Int64, ir::Constant{ int64_t(42) });

	ir::Instr c0;
	c0.op = ir::Op::Const;
	c0.output = v0;
	c0.constVal = ir::Constant{ int64_t(42) };
	ir::Instr ret;
	ret.op = ir::Op::Ret;
	ret.inputs = { v0 };

	AddInstr(fn, 0, c0);
	AddInstr(fn, 0, ret);

	DeadCodeElim dce;
	bool changed = dce.Run(fn);
	EXPECT_FALSE(changed); // v0 is used by ret, nothing to remove
	EXPECT_EQ(fn.blocks[0].instrs.size(), 2U);
}

TEST(Optimizer, UnreachableBlockRemoved)
{
	ir::Function fn = MakeSimpleFn("ube");

	// Block 0 → jmp block 1, block 2 unreachable
	fn.blocks.push_back(ir::Block{ "after", BlockId{ 1 }, {} });
	fn.blocks.push_back(ir::Block{ "dead", BlockId{ 2 }, {} });

	ir::Instr jmp;
	jmp.op = ir::Op::Jmp;
	jmp.trueTarget = BlockId{ 1 };
	ir::Instr ret;
	ret.op = ir::Op::Ret;

	fn.blocks[0].instrs.push_back(jmp);
	fn.blocks[1].instrs.push_back(ret);
	fn.blocks[2].instrs.push_back(ret);

	UnreachableBlockElim ube;
	bool changed = ube.Run(fn);
	EXPECT_TRUE(changed);
	EXPECT_EQ(fn.blocks.size(), 2U);
}

TEST(Optimizer, JumpSimplificationFoldsTrue)
{
	ir::Function fn = MakeSimpleFn("js");
	fn.blocks.push_back(ir::Block{ "then", BlockId{ 1 }, {} });
	fn.blocks.push_back(ir::Block{ "else_", BlockId{ 2 }, {} });

	// v0 = const true
	ValueId v0 = AddValue(fn, DataType::Bool, ir::Constant{ true });
	ir::Instr c0;
	c0.op = ir::Op::Const;
	c0.output = v0;
	c0.constVal = ir::Constant{ true };
	ir::Instr br;
	br.op = ir::Op::BrTrue;
	br.inputs = { v0 };
	br.trueTarget = BlockId{ 1 };
	br.falseTarget = BlockId{ 2 };

	fn.blocks[0].instrs.push_back(c0);
	fn.blocks[0].instrs.push_back(br);
	fn.blocks[1].instrs.push_back(ir::Instr{ ir::Op::Ret, {}, {}, {}, {}, {}, {}, {} });
	fn.blocks[2].instrs.push_back(ir::Instr{ ir::Op::Ret, {}, {}, {}, {}, {}, {}, {} });

	JumpSimplification js;
	bool changed = js.Run(fn);
	EXPECT_TRUE(changed);
	// The BrTrue should have become Jmp to block 1 (taken branch).
	auto& br2 = fn.blocks[0].instrs.back();
	EXPECT_EQ(br2.op, ir::Op::Jmp);
	EXPECT_EQ(br2.trueTarget, BlockId{ 1 });
}

TEST(Optimizer, JumpSimplificationFoldsFalseAndClearsElseEdge)
{
	// Given
	ir::Function fn = MakeSimpleFn("js_false");
	fn.blocks.push_back(ir::Block{ "then", BlockId{ 1 }, {} });
	fn.blocks.push_back(ir::Block{ "else_", BlockId{ 2 }, {} });

	ValueId valueId = AddValue(fn, DataType::Bool, ir::Constant{ false });
	AddInstr(fn, 0, ir::Instr{ ir::Op::BrTrue, { valueId }, {}, BlockId{ 1 }, BlockId{ 2 }, {}, {}, {} });

	// When
	JumpSimplification simplification;
	const bool changed = simplification.Run(fn);

	// Then
	ASSERT_TRUE(changed);

	const ir::Instr& instruction = fn.blocks[0].instrs.front();
	EXPECT_EQ(instruction.op, ir::Op::Jmp);
	EXPECT_EQ(instruction.trueTarget, BlockId{ 2 });
	EXPECT_FALSE(instruction.falseTarget.has_value());
	EXPECT_TRUE(instruction.inputs.empty());
}

TEST(Optimizer, ModuleRunAggregatesFunctionChanges)
{
	// Given
	ir::Function fn = MakeSimpleFn("module_fn");
	ValueId leftValue = AddValue(fn, DataType::Int64, ir::Constant{ int64_t(1) });
	ValueId rightValue = AddValue(fn, DataType::Int64, ir::Constant{ int64_t(2) });
	ValueId sumValue = AddValue(fn, DataType::Int64);
	AddInstr(fn, 0, ir::Instr{ ir::Op::Add, { leftValue, rightValue }, sumValue, {}, {}, {}, {}, {} });

	ir::Module module{};
	module.name = "module";
	module.functions.push_back(std::move(fn));

	// When
	Optimizer optimizer = MakeOptimizer(OptimizationLevel::Basic);

	// Then
	EXPECT_TRUE(optimizer.Run(module));
	EXPECT_TRUE(module.functions.front().values[sumValue.value].constant.has_value());
}

TEST(Optimizer, LevelNoneHasNoPasses)
{
	auto opt = MakeOptimizer(OptimizationLevel::None);
	EXPECT_EQ(opt.PassCount(), 0U);
}

TEST(Optimizer, LevelBasicHasPasses)
{
	auto opt = MakeOptimizer(OptimizationLevel::Basic);
	EXPECT_GT(opt.PassCount(), 0U);
}

TEST(Optimizer, LevelAggressiveHasMorePasses)
{
	auto basic = MakeOptimizer(OptimizationLevel::Basic);
	auto aggr = MakeOptimizer(OptimizationLevel::Aggressive);
	EXPECT_GE(aggr.PassCount(), basic.PassCount());
}

TEST(Optimizer, LevelExperimentalMatchesAggressivePipelineShape)
{
	auto aggressive = MakeOptimizer(OptimizationLevel::Aggressive);
	auto experimental = MakeOptimizer(OptimizationLevel::Experimental);
	EXPECT_EQ(experimental.PassCount(), aggressive.PassCount());
}

TEST(Optimizer, ReportNamesOutliveTheOptimizer)
{
	ir::Function fn = MakeSimpleFn("report");
	ir::Instr unused;
	unused.op = ir::Op::Const;
	unused.output = AddValue(fn, DataType::Int64, ir::Constant{ int64_t(1) });
	unused.constVal = ir::Constant{ int64_t(1) };
	AddInstr(fn, 0, unused);
	ir::Module module;
	module.functions.push_back(std::move(fn));

	const OptimizeReport report{ Optimize(module, OptimizationLevel::Basic) };

	ASSERT_FALSE(report.firedPasses.empty());
	EXPECT_EQ(report.firedPasses.back(), "dead-code-elim");
}

namespace
{
	std::string Outcome(const asmstudio::engine::Session& session)
	{
		const auto run{ session.Run("main") };
		return run ? asmstudio::engine::ValueText(run->value) : std::string{ SimErrorName(run.error()) };
	}
} // namespace

TEST(Optimizer, KeepsTheOutcomeOfRandomPrograms)
{
	std::uint32_t state{ 1234 }; // a fixed seed repeats a failure
	for (int program{ 0 }; program < 2000; ++program)
	{
		const std::string source{ asmstudio::testing::RandomProgram(state) };
		const auto plain{ asmstudio::engine::Session::FromText(source) };
		ASSERT_TRUE(plain.has_value()) << source;
		const std::string expected{ Outcome(*plain) };

		for (const auto level : { OptimizationLevel::Basic, OptimizationLevel::Aggressive })
		{
			auto optimized{ asmstudio::engine::Session::FromText(source) };
			ASSERT_TRUE(optimized.has_value());
			optimized->Optimize(level);
			ASSERT_EQ(Outcome(*optimized), expected) << source;
		}
	}
}

TEST(Optimizer, ShrinksAProgramOfConstants)
{
	auto session{ asmstudio::engine::Session::FromText("mov r0, 2\nadd r0, 3\nmul r0, 4\nret\n") };
	ASSERT_TRUE(session.has_value());

	session->Optimize(OptimizationLevel::Basic);

	ASSERT_EQ(session->Module().functions[0].blocks.size(), 1U);
	EXPECT_EQ(session->Module().functions[0].blocks[0].instrs.size(), 2U); // the constant and the return
	EXPECT_EQ(Outcome(*session), "20");
}
