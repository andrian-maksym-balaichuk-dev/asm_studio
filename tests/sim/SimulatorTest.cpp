#include <asmstudio/dsl/Expr.h>
#include <asmstudio/dsl/Function.h>
#include <asmstudio/dsl/Lowering.h>
#include <asmstudio/ir/Module.h>
#include <asmstudio/sim/Simulator.h>
#include <asmstudio/support/Diagnostic.h>

#include <algorithm>
#include <gtest/gtest.h>
#include <string_view>
#include <utility>

using namespace asmstudio;

// Helper: lower a single Function to an ir::Module.
static ir::Module LowerFn(std::string_view name, auto&& setup)
{
	auto fn = std::make_unique<Function>(std::string(name));
	setup(*fn);
	std::vector<std::unique_ptr<Function>> fns;
	fns.push_back(std::move(fn));
	DiagnosticBag diags;
	return Lower(name, fns, diags);
}

static ValueId PushValue(ir::Function& function, DataType type, std::optional<ir::Constant> constant = std::nullopt)
{
	const ValueId valueId{ static_cast<std::uint32_t>(function.values.size()) };
	function.values.push_back(ir::Value{ type, std::move(constant) });
	return valueId;
}

static ir::Module MakeManualModule()
{
	ir::Module module{};
	module.name = "manual";

	ir::Function callee{};
	callee.name = "callee";
	const ValueId calleeReturnValue{ PushValue(callee, DataType::Int64, ir::Constant{ int64_t(11) }) };
	callee.blocks.push_back(
	    ir::Block{ "entry", BlockId{ 0 }, { ir::Instr{ ir::Op::Ret, { calleeReturnValue }, {}, {}, {}, {}, {}, {} } } });

	ir::Function mainFunction{};
	mainFunction.name = "main";
	const ValueId leftValue{ PushValue(mainFunction, DataType::Int64, ir::Constant{ int64_t(8) }) };
	const ValueId rightValue{ PushValue(mainFunction, DataType::Int64, ir::Constant{ int64_t(2) }) };
	const ValueId copiedValue{ PushValue(mainFunction, DataType::Int64) };
	const ValueId subValue{ PushValue(mainFunction, DataType::Int64) };
	const ValueId mulValue{ PushValue(mainFunction, DataType::Int64) };
	const ValueId divValue{ PushValue(mainFunction, DataType::Int64) };
	const ValueId modValue{ PushValue(mainFunction, DataType::Int64) };
	const ValueId andValue{ PushValue(mainFunction, DataType::Int64) };
	const ValueId orValue{ PushValue(mainFunction, DataType::Int64) };
	const ValueId xorValue{ PushValue(mainFunction, DataType::Int64) };
	const ValueId shlValue{ PushValue(mainFunction, DataType::Int64) };
	const ValueId shrValue{ PushValue(mainFunction, DataType::Int64) };
	const ValueId negValue{ PushValue(mainFunction, DataType::Int64) };
	const ValueId notValue{ PushValue(mainFunction, DataType::Int64) };
	const ValueId cmpValue{ PushValue(mainFunction, DataType::Bool) };

	ir::Block entryBlock{ "entry", BlockId{ 0 }, {} };
	entryBlock.instrs.push_back(ir::Instr{ ir::Op::Copy, { leftValue }, copiedValue, {}, {}, {}, {}, {} });
	entryBlock.instrs.push_back(ir::Instr{ ir::Op::Sub, { copiedValue, rightValue }, subValue, {}, {}, {}, {}, {} });
	entryBlock.instrs.push_back(ir::Instr{ ir::Op::Mul, { subValue, rightValue }, mulValue, {}, {}, {}, {}, {} });
	entryBlock.instrs.push_back(ir::Instr{ ir::Op::Div, { mulValue, rightValue }, divValue, {}, {}, {}, {}, {} });
	entryBlock.instrs.push_back(ir::Instr{ ir::Op::Mod, { divValue, rightValue }, modValue, {}, {}, {}, {}, {} });
	entryBlock.instrs.push_back(ir::Instr{ ir::Op::And, { modValue, rightValue }, andValue, {}, {}, {}, {}, {} });
	entryBlock.instrs.push_back(ir::Instr{ ir::Op::Or, { andValue, rightValue }, orValue, {}, {}, {}, {}, {} });
	entryBlock.instrs.push_back(ir::Instr{ ir::Op::Xor, { orValue, rightValue }, xorValue, {}, {}, {}, {}, {} });
	entryBlock.instrs.push_back(ir::Instr{ ir::Op::Shl, { xorValue, rightValue }, shlValue, {}, {}, {}, {}, {} });
	entryBlock.instrs.push_back(ir::Instr{ ir::Op::Shr, { shlValue, rightValue }, shrValue, {}, {}, {}, {}, {} });
	entryBlock.instrs.push_back(ir::Instr{ ir::Op::Neg, { shrValue }, negValue, {}, {}, {}, {}, {} });
	entryBlock.instrs.push_back(ir::Instr{ ir::Op::Not, { negValue }, notValue, {}, {}, {}, {}, {} });
	entryBlock.instrs.push_back(ir::Instr{ ir::Op::Cmp, { notValue, rightValue }, cmpValue, {}, {}, {}, CmpKind::Ne, {} });
	entryBlock.instrs.push_back(ir::Instr{ ir::Op::BrTrue, { cmpValue }, {}, BlockId{ 1 }, BlockId{ 2 }, {}, {}, {} });

	ir::Block thenBlock{ "then", BlockId{ 1 }, {} };
	thenBlock.instrs.push_back(ir::Instr{ ir::Op::Call, {}, {}, {}, {}, std::string{ "callee" }, {}, {} });
	thenBlock.instrs.push_back(ir::Instr{ ir::Op::Jmp, {}, {}, BlockId{ 2 }, {}, {}, {}, {} });

	ir::Block exitBlock{ "exit", BlockId{ 2 }, {} };
	exitBlock.instrs.push_back(ir::Instr{ ir::Op::Ret, { notValue }, {}, {}, {}, {}, {}, {} });

	mainFunction.blocks.push_back(std::move(entryBlock));
	mainFunction.blocks.push_back(std::move(thenBlock));
	mainFunction.blocks.push_back(std::move(exitBlock));

	module.functions.push_back(std::move(mainFunction));
	module.functions.push_back(std::move(callee));
	return module;
}

// ---------------------------------------------------------------------------
// Core simulator execution paths
// ---------------------------------------------------------------------------

TEST(Simulator, UnknownFunctionError)
{
	// Given
	auto module = LowerFn("m", [](Function& function) { function.Return(); });
	Simulator simulator(module);

	// When
	auto result = simulator.Run("nonexistent");

	// Then
	ASSERT_FALSE(result.has_value());
	EXPECT_EQ(result.error(), SimError::UnknownFunction);
}

TEST(Simulator, ReturnVoid)
{
	// Given
	auto module = LowerFn("m", [](Function& function) { function.Return(); });
	Simulator simulator(module);

	// When
	auto result = simulator.Run("m");

	// Then
	ASSERT_TRUE(result.has_value());
	EXPECT_FALSE(result->has_value());
}

TEST(Simulator, ReturnConstant)
{
	// Given
	auto module = LowerFn("m", [](Function& function) { function.Return(Expr(int64_t(42))); });
	Simulator simulator(module);

	// When
	auto result = simulator.Run("m");

	// Then
	ASSERT_TRUE(result.has_value());
	ASSERT_TRUE(result->has_value());
	EXPECT_EQ(std::get<int64_t>(**result), 42);
}

TEST(Simulator, AssignAndReturn)
{
	// Given
	auto mod = LowerFn("m", [](Function& fn) {
		Variable& x = fn.CreateInt("x", 0);
		fn.Assign(x, Expr(int64_t(7)));
		fn.Return(Expr(x));
	});
	Simulator sim(mod);

	// When
	auto result = sim.Run("m");

	// Then
	ASSERT_TRUE(result.has_value());
	ASSERT_TRUE(result->has_value());
	EXPECT_EQ(std::get<int64_t>(**result), 7);
}

TEST(Simulator, SimpleAddition)
{
	// Given
	auto module = LowerFn("m", [](Function& function) {
		Variable& leftValue = function.CreateInt("a", 0);
		Variable& rightValue = function.CreateInt("b", 0);
		function.Assign(leftValue, Expr(int64_t(3)));
		function.Assign(rightValue, Expr(int64_t(4)));
		function.Return(Add(Expr(leftValue), Expr(rightValue)));
	});
	Simulator simulator(module);

	// When
	auto result = simulator.Run("m");

	// Then
	ASSERT_TRUE(result.has_value());
	ASSERT_TRUE(result->has_value());
	EXPECT_EQ(std::get<int64_t>(**result), 7);
}

TEST(Simulator, WhileLoopSum)
{
	// Given: a loop that sums 0+1+2+...+9 = 45
	auto mod = LowerFn("sum", [](Function& fn) {
		Variable& i = fn.CreateInt("i", 0);
		Variable& total = fn.CreateInt("total", 0);
		fn.Assign(i, Expr(int64_t(0)));
		fn.Assign(total, Expr(int64_t(0)));
		fn.WhileLoop(i < int64_t(10), [&] {
			fn.Assign(total, Add(Expr(total), Expr(i)));
			fn.Assign(i, Add(Expr(i), Expr(int64_t(1))));
		});
		fn.Return(Expr(total));
	});
	Simulator sim(mod);

	// When
	auto result = sim.Run("sum");

	// Then
	ASSERT_TRUE(result.has_value());
	ASSERT_TRUE(result->has_value());
	EXPECT_EQ(std::get<int64_t>(**result), 45);
}

TEST(Simulator, IfBranchTaken)
{
	// Given
	auto module = LowerFn("m", [](Function& function) {
		Variable& value = function.CreateInt("x", 0);
		function.Assign(value, Expr(int64_t(1)));
		function.If(value > int64_t(0), [&] { function.Assign(value, Expr(int64_t(100))); });
		function.Return(Expr(value));
	});
	Simulator simulator(module);

	// When
	auto result = simulator.Run("m");

	// Then
	ASSERT_TRUE(result.has_value());
	ASSERT_TRUE(result->has_value());
	EXPECT_EQ(std::get<int64_t>(**result), 100);
}

TEST(Simulator, IfBranchNotTaken)
{
	// Given
	auto module = LowerFn("m", [](Function& function) {
		Variable& value = function.CreateInt("x", 0);
		function.Assign(value, Expr(int64_t(-1)));
		function.If(value > int64_t(0), [&] { function.Assign(value, Expr(int64_t(100))); });
		function.Return(Expr(value));
	});
	Simulator simulator(module);

	// When
	auto result = simulator.Run("m");

	// Then
	ASSERT_TRUE(result.has_value());
	ASSERT_TRUE(result->has_value());
	EXPECT_EQ(std::get<int64_t>(**result), -1);
}

TEST(Simulator, IfElseFalseArm)
{
	// Given
	auto module = LowerFn("m", [](Function& function) {
		Variable& value = function.CreateInt("x", 0);
		function.Assign(value, Expr(int64_t(0)));
		function.IfElse(
		    value > int64_t(0), [&] { function.Assign(value, Expr(int64_t(1))); },
		    [&] { function.Assign(value, Expr(int64_t(-1))); });
		function.Return(Expr(value));
	});
	Simulator simulator(module);

	// When
	auto result = simulator.Run("m");

	// Then
	ASSERT_TRUE(result.has_value());
	ASSERT_TRUE(result->has_value());
	EXPECT_EQ(std::get<int64_t>(**result), -1);
}

TEST(Simulator, RewindRestoresState)
{
	// Given
	auto mod = LowerFn("m", [](Function& fn) { fn.Return(Expr(int64_t(1))); });
	Simulator sim(mod);
	std::ignore = sim.Run("m");

	// When
	EXPECT_TRUE(sim.Done()); // run() finished
	sim.Rewind(1);

	// Then: rewind restores a prior snapshot, so execution is no longer complete.
	EXPECT_FALSE(sim.Done()); // rewound to mid-execution state
}

TEST(Simulator, Reset)
{
	// Given
	auto mod = LowerFn("m", [](Function& fn) { fn.Return(Expr(int64_t(5))); });
	Simulator sim(mod);
	std::ignore = sim.Run("m");

	// When
	sim.Reset();
	auto result = sim.Run("m");

	// Then: after reset, the same program should run cleanly again.
	ASSERT_TRUE(result.has_value());
	EXPECT_EQ(std::get<int64_t>(**result), 5);
}

TEST(Simulator, DivisionByZeroError)
{
	// Given
	auto module = LowerFn("m", [](Function& function) {
		Variable& numerator = function.CreateInt("a", 0);
		Variable& denominator = function.CreateInt("b", 0);
		function.Assign(numerator, Expr(int64_t(10)));
		function.Assign(denominator, Expr(int64_t(0)));
		function.Return(Div(Expr(numerator), Expr(denominator)));
	});

	Simulator simulator(module);

	// When
	const auto result = simulator.Run("m");

	// Then
	ASSERT_FALSE(result.has_value());
	EXPECT_EQ(result.error(), SimError::DivisionByZero);
}

TEST(Simulator, StepReturnsFalseWhenDone)
{
	auto module = LowerFn("m", [](Function& function) { function.Return(); });
	Simulator simulator(module);
	const auto result = simulator.Step();
	ASSERT_TRUE(result.has_value());
	EXPECT_FALSE(*result);
}

TEST(Simulator, MaxStepsExceeded)
{
	// Given
	auto module = LowerFn("spin", [](Function& function) {
		Variable& counter = function.CreateInt("counter", 0);
		function.Assign(counter, Expr(int64_t(0)));
		function.WhileLoop(counter >= int64_t(0), [&] { function.Assign(counter, Expr(counter)); });
		function.Return();
	});

	Simulator simulator(module, 4);

	// When
	const auto result = simulator.Run("spin");

	// Then
	ASSERT_FALSE(result.has_value());
	EXPECT_EQ(result.error(), SimError::MaxStepsExceeded);
}

TEST(Simulator, ManualIrCoversArithmeticCallsAndTrace)
{
	// Given
	const ir::Module module = MakeManualModule();
	Simulator simulator(module);

	// When
	const auto result = simulator.Run("main");

	// Then
	ASSERT_TRUE(result.has_value());
	ASSERT_TRUE(result->has_value());
	EXPECT_EQ(std::get<int64_t>(**result), -1);

	const auto trace{ simulator.Trace() };
	const auto visits{ [&trace](std::string_view name) {
		return std::ranges::any_of(trace, [name](const TraceStep& entry) { return entry.function == name; });
	} };
	EXPECT_TRUE(visits("main"));
	EXPECT_TRUE(visits("callee"));
}

TEST(Simulator, TypeMismatchWhenReturningUnsetValue)
{
	// Given
	ir::Module module{};
	module.name = "mismatch";

	ir::Function function{};
	function.name = "main";
	const ValueId missingValue{ PushValue(function, DataType::Int64) };
	const ValueId outputValue{ PushValue(function, DataType::Int64) };
	function.blocks.push_back(
	    ir::Block{ "entry",
	               BlockId{ 0 },
	               {
	                   ir::Instr{ ir::Op::Copy, { missingValue }, outputValue, {}, {}, {}, {}, {} },
	                   ir::Instr{ ir::Op::Ret, { outputValue }, {}, {}, {}, {}, {}, {} },
	               } });
	module.functions.push_back(std::move(function));

	Simulator simulator(module);

	// When
	const auto result = simulator.Run("main");

	// Then
	ASSERT_FALSE(result.has_value());
	EXPECT_EQ(result.error(), SimError::TypeMismatch);
}

TEST(Simulator, UnreachableInstructionOnMissingTargetBlock)
{
	// Given
	ir::Module module{};
	module.name = "unreachable";

	ir::Function function{};
	function.name = "main";
	function.blocks.push_back(
	    ir::Block{ "entry", BlockId{ 0 }, { ir::Instr{ ir::Op::Jmp, {}, {}, BlockId{ 99 }, {}, {}, {}, {} } } });
	module.functions.push_back(std::move(function));

	Simulator simulator(module);

	// When
	const auto result = simulator.Run("main");

	// Then
	ASSERT_FALSE(result.has_value());
	EXPECT_EQ(result.error(), SimError::UnreachableInstruction);
}

TEST(Simulator, StackOverflowWhenDepthLimitIsTooSmall)
{
	// Given
	ir::Module module{};
	module.name = "stack";

	ir::Function function{};
	function.name = "main";
	function.blocks.push_back(ir::Block{ "entry", BlockId{ 0 }, { ir::Instr{ ir::Op::Ret, {}, {}, {}, {}, {}, {}, {} } } });
	module.functions.push_back(std::move(function));

	Simulator simulator(module, Simulator::KDefaultMaxSteps, 0);

	// When
	const auto result = simulator.Run("main");

	// Then
	ASSERT_FALSE(result.has_value());
	EXPECT_EQ(result.error(), SimError::StackOverflow);
}

TEST(Simulator, StepAdvancesAfterLargeRewind)
{
	// Given
	const ir::Module module = MakeManualModule();
	Simulator simulator(module);

	ASSERT_TRUE(simulator.Run("main").has_value());

	// When
	simulator.Rewind(1);
	const auto stepResult = simulator.Step();

	// Then
	ASSERT_TRUE(stepResult.has_value());
	EXPECT_FALSE(simulator.Done());
}

TEST(Simulator, ErrorNamesRemainStable)
{
	EXPECT_EQ(SimErrorName(SimError::DivisionByZero), "division by zero");
	EXPECT_EQ(SimErrorName(SimError::UnknownFunction), "unknown function");
	EXPECT_EQ(SimErrorName(SimError::StackOverflow), "stack overflow");
	EXPECT_EQ(SimErrorName(SimError::TypeMismatch), "type mismatch");
	EXPECT_EQ(SimErrorName(SimError::UnreachableInstruction), "unreachable instruction");
	EXPECT_EQ(SimErrorName(SimError::MaxStepsExceeded), "max steps exceeded");
}
