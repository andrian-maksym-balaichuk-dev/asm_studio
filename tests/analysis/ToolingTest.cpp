#include <asmstudio/analysis/CfgDot.h>
#include <asmstudio/analysis/Explain.h>
#include <asmstudio/dsl/Expr.h>
#include <asmstudio/dsl/Function.h>
#include <asmstudio/dsl/Lowering.h>
#include <asmstudio/emit/PseudoEmitter.h>
#include <asmstudio/support/Diagnostic.h>

#include <gtest/gtest.h>

using namespace asmstudio;

namespace
{
	ir::Module BuildModule(std::string_view moduleName, auto&& setup)
	{
		auto function = std::make_unique<Function>("main");
		setup(*function);

		std::vector<std::unique_ptr<Function>> functions{};
		functions.push_back(std::move(function));

		DiagnosticBag diagnostics{};
		return Lower(moduleName, functions, diagnostics);
	}

	ValueId AppendValue(ir::Function& function, DataType dataType, std::optional<ir::Constant> constant = std::nullopt)
	{
		const ValueId valueId{ static_cast<std::uint32_t>(function.values.size()) };
		function.values.push_back(ir::Value{ dataType, constant });
		return valueId;
	}

	ir::Function MakeManualToolingFunction()
	{
		ir::Function function{};
		function.name = "manual";

		const ValueId boolValue{ AppendValue(function, DataType::Bool) };
		const ValueId intValue{ AppendValue(function, DataType::Int64) };
		const ValueId uintValue{ AppendValue(function, DataType::UInt64) };
		const ValueId floatValue{ AppendValue(function, DataType::Float64) };
		const ValueId cmpValue{ AppendValue(function, DataType::Bool) };
		const ValueId callValue{ AppendValue(function, DataType::Int64) };
		const ValueId copyValue{ AppendValue(function, DataType::Int64) };
		const ValueId mathValue{ AppendValue(function, DataType::Int64) };

		ir::Block entryBlock{ "entry \"quoted\"", BlockId{ 0 }, {} };
		entryBlock.instrs.push_back(ir::Instr{ ir::Op::Const, {}, boolValue, {}, {}, {}, {}, ir::Constant{ true } });
		entryBlock.instrs.push_back(ir::Instr{ ir::Op::Const, {}, intValue, {}, {}, {}, {}, ir::Constant{ int64_t(7) } });
		entryBlock.instrs.push_back(ir::Instr{ ir::Op::Const, {}, uintValue, {}, {}, {}, {}, ir::Constant{ uint64_t(9) } });
		entryBlock.instrs.push_back(ir::Instr{ ir::Op::Const, {}, floatValue, {}, {}, {}, {}, ir::Constant{ 1.5 } });
		entryBlock.instrs.push_back(ir::Instr{ ir::Op::Copy, { intValue }, copyValue, {}, {}, {}, {}, {} });
		entryBlock.instrs.push_back(ir::Instr{ ir::Op::Add, { intValue, copyValue }, mathValue, {}, {}, {}, {}, {} });
		entryBlock.instrs.push_back(ir::Instr{ ir::Op::Cmp, { intValue, copyValue }, cmpValue, {}, {}, {}, CmpKind::Eq, {} });
		entryBlock.instrs.push_back(ir::Instr{ ir::Op::Call, { intValue }, callValue, {}, {}, std::string{ "helper" }, {}, {} });
		entryBlock.instrs.push_back(ir::Instr{ ir::Op::Load, { intValue }, copyValue, {}, {}, {}, {}, {} });
		entryBlock.instrs.push_back(ir::Instr{ ir::Op::Store, { intValue, copyValue }, {}, {}, {}, {}, {}, {} });
		entryBlock.instrs.push_back(ir::Instr{ ir::Op::BrTrue, { boolValue }, {}, BlockId{ 1 }, BlockId{ 2 }, {}, {}, {} });

		ir::Block thenBlock{ "then", BlockId{ 1 }, {} };
		thenBlock.instrs.push_back(ir::Instr{ ir::Op::Jmp, {}, {}, BlockId{ 0 }, {}, {}, {}, {} });

		ir::Block elseBlock{ "else", BlockId{ 2 }, {} };
		elseBlock.instrs.push_back(ir::Instr{ ir::Op::Ret, { callValue }, {}, {}, {}, {}, {}, {} });

		function.blocks.push_back(std::move(entryBlock));
		function.blocks.push_back(std::move(thenBlock));
		function.blocks.push_back(std::move(elseBlock));
		return function;
	}
} // namespace

// ---------------------------------------------------------------------------
// Tool output smoke tests
// ---------------------------------------------------------------------------

TEST(Tooling, PseudoEmitterPrintsInstructions)
{
	// Given
	const ir::Module module = BuildModule("pseudo", [](Function& function) {
		Variable& value = function.CreateInt("value", 0);
		function.Assign(value, Expr(int64_t(42)));
		function.Return(Expr(value));
	});

	// When
	const std::string assembly = EmitPseudoAsm(module);

	// Then
	EXPECT_NE(assembly.find("main:"), std::string::npos);
	EXPECT_NE(assembly.find("const"), std::string::npos);
	EXPECT_NE(assembly.find("ret"), std::string::npos);
}

TEST(Tooling, ExplainDescribesFunctionAndModule)
{
	const ir::Module module = BuildModule("explained", [](Function& function) {
		Variable& value = function.CreateInt("value", 0);
		function.Assign(value, Expr(int64_t(7)));
		function.Return(Expr(value));
	});

	const std::string functionDescription = Explain(module.functions.front());
	EXPECT_NE(functionDescription.find("Function 'main'"), std::string::npos);
	EXPECT_NE(functionDescription.find("returns"), std::string::npos);

	const std::string moduleDescription = Explain(module);
	EXPECT_NE(moduleDescription.find("Module 'explained'"), std::string::npos);
}

TEST(Tooling, CfgDotIncludesBlocksAndEdges)
{
	const ir::Module module = BuildModule("cfg", [](Function& function) {
		Variable& index = function.CreateInt("i", 0);
		function.WhileLoop(index < int64_t(2), [&] { function.Assign(index, Add(Expr(index), Expr(int64_t(1)))); });
		function.Return();
	});

	const std::string functionDot = ToDot(module.functions.front());
	EXPECT_NE(functionDot.find("digraph main"), std::string::npos);
	EXPECT_NE(functionDot.find("brtrue"), std::string::npos);

	const std::string moduleDot = ToDot(module);
	EXPECT_NE(moduleDot.find("digraph cfg"), std::string::npos);
}

TEST(Tooling, PseudoEmitterFormatsMetadataAndControlFlow)
{
	const ir::Function function = MakeManualToolingFunction();

	const std::string assembly = EmitPseudoAsm(function);
	EXPECT_NE(assembly.find("const true"), std::string::npos);
	EXPECT_NE(assembly.find("const 9"), std::string::npos);
	EXPECT_NE(assembly.find("const 1.500000"), std::string::npos);
	EXPECT_NE(assembly.find("cmp.eq"), std::string::npos);
	EXPECT_NE(assembly.find("call helper"), std::string::npos);
	EXPECT_NE(assembly.find("else .blk_2"), std::string::npos);
	EXPECT_NE(assembly.find("; i64"), std::string::npos);
}

TEST(Tooling, ExplainCountsControlFlowAndInstructionKinds)
{
	// Given
	ir::Module module{};
	module.name = "manual_mod";
	module.functions.push_back(MakeManualToolingFunction());

	ir::Function linearFunction{};
	linearFunction.name = "linear";
	linearFunction.blocks.push_back(ir::Block{ "entry", BlockId{ 0 }, {} });
	module.functions.push_back(linearFunction);

	// When
	const std::string manualDescription = Explain(module.functions.front());
	const std::string linearDescription = Explain(module.functions.back());
	const std::string moduleDescription = Explain(module);

	// Then
	EXPECT_NE(manualDescription.find("loops     : 1"), std::string::npos);
	EXPECT_NE(manualDescription.find("branches  : 1"), std::string::npos);
	EXPECT_NE(manualDescription.find("comparisons: 1"), std::string::npos);
	EXPECT_NE(manualDescription.find("calls     : 1"), std::string::npos);
	EXPECT_NE(manualDescription.find("memory loads : 1"), std::string::npos);
	EXPECT_NE(manualDescription.find("memory stores: 1"), std::string::npos);
	EXPECT_NE(manualDescription.find("returns   : value"), std::string::npos);

	EXPECT_NE(linearDescription.find("linear (no control flow)"), std::string::npos);
	EXPECT_NE(linearDescription.find("falls through"), std::string::npos);

	EXPECT_NE(moduleDescription.find("Module 'manual_mod'"), std::string::npos);
	EXPECT_NE(moduleDescription.find("Function 'linear'"), std::string::npos);
}

TEST(Tooling, CfgDotEscapesQuotedLabelsAndEdges)
{
	const ir::Function function = MakeManualToolingFunction();

	const std::string dot = ToDot(function);
	EXPECT_NE(dot.find("entry \\\"quoted\\\""), std::string::npos);
	EXPECT_NE(dot.find("label=\"T\""), std::string::npos);
	EXPECT_NE(dot.find("label=\"F\""), std::string::npos);
	EXPECT_NE(dot.find("v0 = const"), std::string::npos);
}
