#include <asmstudio/dsl/Expr.h>
#include <asmstudio/dsl/Function.h>
#include <asmstudio/dsl/Lowering.h>
#include <asmstudio/dsl/Program.h>
#include <asmstudio/ir/Module.h>
#include <asmstudio/support/Diagnostic.h>

#include <gtest/gtest.h>

#include <unordered_map>

using namespace asmstudio;

// Helper: build an ir::Module from a single Function built via lambda.
static ir::Module BuildModule(std::string_view name, auto&& setup)
{
	auto fn = std::make_unique<Function>(std::string(name));
	setup(*fn);
	std::vector<std::unique_ptr<Function>> fns;
	fns.push_back(std::move(fn));
	DiagnosticBag diags;
	return Lower(name, fns, diags);
}

TEST(IR, EmptyFunctionHasEntryBlock)
{
	// Given / When
	auto mod = BuildModule("empty", [](Function&) {});

	// Then
	ASSERT_EQ(mod.functions.size(), 1U);
	EXPECT_FALSE(mod.functions[0].blocks.empty());
}

TEST(IR, ConstAssignCreatesConstInstr)
{
	// Given / When
	auto mod = BuildModule("const_assign", [](Function& fn) {
		Variable& x = fn.CreateInt("x", 0);
		fn.Assign(x, Expr(int64_t(42)));
	});
	const ir::Function& irFn = mod.functions[0];
	bool foundConst = false;
	for (const auto& blk : irFn.blocks)
	{
		for (const auto& ins : blk.instrs)
		{
			if (ins.op == ir::Op::Const && ins.constVal)
			{
				if (std::holds_alternative<int64_t>(*ins.constVal) && std::get<int64_t>(*ins.constVal) == 42)
				{
					foundConst = true;
				}
			}
		}
	}
	// Then
	EXPECT_TRUE(foundConst);
}

TEST(IR, ReturnEmitsRetInstr)
{
	auto mod = BuildModule("return_val", [](Function& fn) { fn.Return(Expr(int64_t(99))); });
	const ir::Function& irFn = mod.functions[0];
	bool foundRet = false;
	for (const auto& blk : irFn.blocks)
	{
		for (const auto& ins : blk.instrs)
		{
			if (ins.op == ir::Op::Ret)
			{
				foundRet = true;
			}
		}
	}
	EXPECT_TRUE(foundRet);
}

TEST(IR, WhileLoopCreatesMultipleBlocks)
{
	auto mod = BuildModule("while_fn", [](Function& fn) {
		Variable& i = fn.CreateInt("i", 0);
		fn.WhileLoop(i < int64_t(10), [&] { fn.Assign(i, Add(Expr(i), Expr(int64_t(1)))); });
		fn.Return();
	});
	const ir::Function& irFn = mod.functions[0];
	// while → at least 3 blocks: entry, cond/body, after
	EXPECT_GE(irFn.blocks.size(), 3U);
}

TEST(IR, IfStmtCreatesBrTrueInstr)
{
	auto mod = BuildModule("if_fn", [](Function& fn) {
		Variable& x = fn.CreateInt("x", 5);
		fn.If(x > int64_t(0), [&] { fn.Assign(x, Expr(int64_t(0))); });
		fn.Return();
	});
	const ir::Function& irFn = mod.functions[0];
	bool foundBranch = false;
	for (const auto& blk : irFn.blocks)
	{
		for (const auto& ins : blk.instrs)
		{
			if (ins.op == ir::Op::BrTrue)
			{
				foundBranch = true;
			}
		}
	}
	EXPECT_TRUE(foundBranch);
}

TEST(IR, ModuleHasCorrectName)
{
	auto mod = BuildModule("mymodule", [](Function&) {});
	EXPECT_EQ(mod.name, "mymodule");
}

TEST(IR, ValuesTablePopulated)
{
	auto mod = BuildModule("vals", [](Function& fn) {
		Variable& x = fn.CreateInt("x", 7);
		fn.Assign(x, Expr(int64_t(7)));
	});
	const ir::Function& irFn = mod.functions[0];
	EXPECT_FALSE(irFn.values.empty());
}

TEST(IR, ModuleLookupFindsFunction)
{
	auto module = BuildModule("lookup_mod", [](Function& function) { function.Return(); });
	EXPECT_NE(module.FindFunction("lookup_mod"), nullptr);
	EXPECT_EQ(module.FindFunction("missing"), nullptr);
}

TEST(IR, FunctionLookupFindsEntryBlock)
{
	auto module = BuildModule("lookup_block", [](Function& function) { function.Return(); });
	const ir::Function& irFunction = module.functions[0];
	ASSERT_NE(irFunction.EntryBlock(), nullptr);
	EXPECT_EQ(irFunction.FindBlock(irFunction.EntryBlock()->id), irFunction.EntryBlock());
}

TEST(IR, InstructionExposesOpcodeBehavior)
{
	ir::Instr branchInstruction{};
	branchInstruction.op = ir::Op::BrTrue;

	ir::Instr addInstruction{};
	addInstruction.op = ir::Op::Add;

	EXPECT_EQ(branchInstruction.OpName(), "brtrue");
	EXPECT_TRUE(branchInstruction.IsTerminator());
	EXPECT_TRUE(addInstruction.IsArithmetic());
	EXPECT_FALSE(addInstruction.IsTerminator());
}

TEST(IR, MutableHelpersAndHashesWorkWithIrContainers)
{
	// Given
	ir::Module module{};
	module.name = "manual";
	module.functions.push_back(ir::Function{ "main", { ir::Block{ "entry", BlockId{ 0 }, {} } }, {}, {} });

	// When
	ir::Function* function = module.FindFunction("main");

	// Then
	ASSERT_NE(function, nullptr);
	ASSERT_NE(function->EntryBlock(), nullptr);
	EXPECT_TRUE(function->EntryBlock()->Empty());

	function->EntryBlock()->instrs.push_back(ir::Instr{ ir::Op::Ret, {}, {}, {}, {}, {}, {}, {} });
	EXPECT_FALSE(function->EntryBlock()->Empty());
	EXPECT_EQ(function->FindBlock(BlockId{ 0 }), function->EntryBlock());
	EXPECT_EQ(function->FindBlock(BlockId{ 99 }), nullptr);
	EXPECT_EQ(module.FindFunction("missing"), nullptr);

	std::unordered_map<ValueId, int, ir::ValueIdHash> valueMap{};
	valueMap.emplace(ValueId{ 1 }, 11);
	EXPECT_EQ(valueMap.at(ValueId{ 1 }), 11);

	std::unordered_map<BlockId, int, ir::BlockIdHash> blockMap{};
	blockMap.emplace(BlockId{ 2 }, 22);
	EXPECT_EQ(blockMap.at(BlockId{ 2 }), 22);
}

TEST(IR, OpcodeHelpersCoverArithmeticAndTerminators)
{
	// Given / When / Then
	EXPECT_EQ(ir::OpName(ir::Op::Load), "load");
	EXPECT_EQ(ir::OpName(ir::Op::Store), "store");
	EXPECT_FALSE(ir::IsArithmeticOp(ir::Op::Call));
	EXPECT_TRUE(ir::IsArithmeticOp(ir::Op::Neg));

	ir::Instr jumpInstruction{};
	jumpInstruction.op = ir::Op::Jmp;
	EXPECT_TRUE(jumpInstruction.IsTerminator());

	ir::Instr retInstruction{};
	retInstruction.op = ir::Op::Ret;
	EXPECT_TRUE(retInstruction.IsTerminator());
}
