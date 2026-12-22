#include <asmstudio/dsl/Lowering.h>
#include <asmstudio/support/Overloaded.h>
#include <span>

#include <asmstudio/dsl/Condition.h>
#include <asmstudio/dsl/Expr.h>
#include <asmstudio/dsl/Function.h>
#include <asmstudio/dsl/Stmt.h>
#include <asmstudio/dsl/Variable.h>

#include <algorithm>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

namespace asmstudio
{
	namespace
	{
		class LoweringContext
		{
		public:
			using VariableTable = std::unordered_map<std::string, ValueId>;

			explicit LoweringContext(ir::Function& function, std::size_t variableCount, DiagnosticBag& /*diagnostics*/)
			: m_function{ function }
			{
				m_variableTable.reserve(variableCount);
			}

			[[nodiscard]] ValueId AllocValue(const DataType type, std::optional<ir::Constant> constant = {})
			{
				ValueId id{ m_nextValue++ };
				m_function.values.push_back(ir::Value{ .type = type, .constant = constant });
				return id;
			}

			[[nodiscard]] BlockId AllocBlock(std::string name)
			{
				const BlockId id{ m_nextBlock++ };
				const std::size_t index{ m_function.blocks.size() };
				m_function.blocks.push_back(ir::Block{ .name = std::move(name), .id = id, .instrs = {} });
				m_blockIndex.emplace(id.value, index);
				return id;
			}

			[[nodiscard]] ir::Block& BlockAt(const BlockId id)
			{
				const auto it{ m_blockIndex.find(id.value) };
				if (it == m_blockIndex.end() || it->second >= m_function.blocks.size())
				{
					throw std::logic_error("LoweringContext::blockAt: unknown block id");
				}
				return m_function.blocks[it->second];
			}

			[[nodiscard]] ir::Value& ValueAt(const ValueId id) noexcept
			{
				return m_function.values[id.value];
			}

			void Emit(const BlockId blockId, ir::Instr instruction)
			{
				BlockAt(blockId).instrs.push_back(std::move(instruction));
			}

			void SetVariable(std::string_view name, ValueId id)
			{
				m_variableTable.insert_or_assign(std::string{ name }, id);
			}

			[[nodiscard]] std::optional<ValueId> LookupVariable(std::string_view name) const
			{
				const auto it{ m_variableTable.find(std::string{ name }) };
				if (it != m_variableTable.end())
				{
					return it->second;
				}
				return std::nullopt;
			}

			[[nodiscard]] std::uint32_t NextLoopIndex() noexcept
			{
				return m_loopCount++;
			}
			[[nodiscard]] std::uint32_t NextIfIndex() noexcept
			{
				return m_ifCount++;
			}

		private:
			ir::Function& m_function;
			std::uint32_t m_nextValue{ 0 };
			std::uint32_t m_nextBlock{ 0 };
			std::uint32_t m_loopCount{ 0 };
			std::uint32_t m_ifCount{ 0 };
			VariableTable m_variableTable;
			std::unordered_map<std::uint32_t, std::size_t> m_blockIndex; // blockId.value → index in blocks vector
		};

		[[nodiscard]] ir::Op BinOpToIrOp(BinOp operation) noexcept
		{
			switch (operation)
			{
			case BinOp::Add: return ir::Op::Add;
			case BinOp::Sub: return ir::Op::Sub;
			case BinOp::Mul: return ir::Op::Mul;
			case BinOp::Div: return ir::Op::Div;
			case BinOp::Mod: return ir::Op::Mod;
			case BinOp::And: return ir::Op::And;
			case BinOp::Or: return ir::Op::Or;
			case BinOp::Xor: return ir::Op::Xor;
			case BinOp::Shl: return ir::Op::Shl;
			case BinOp::Shr: return ir::Op::Shr;
			}
			return ir::Op::Add; // unreachable
		}

		[[nodiscard]] DataType DataTypeFromConstant(const ir::Constant& constant) noexcept
		{
			return std::visit(
			    Overloaded{
			        [](int64_t) -> DataType { return DataType::Int64; },
			        [](uint64_t) -> DataType { return DataType::UInt64; },
			        [](double) -> DataType { return DataType::Float64; },
			        [](bool) -> DataType { return DataType::Bool; },
			    },
			    constant);
		}

		// Forward declaration for mutual recursion between lowerExpression and lowerStatements.
		BlockId LowerStatements(LoweringContext& context, BlockId currentBlock, std::span<const Stmt> statements);

		[[nodiscard]] ValueId LowerExpression(LoweringContext& context, BlockId currentBlock, const ExprNode& expression);

		[[nodiscard]] ValueId LowerConstantExpression(LoweringContext& context, BlockId currentBlock, const ConstExpr& constExpression)
		{
			const DataType dataType{ DataTypeFromConstant(constExpression.value) };
			const ValueId outputId{ context.AllocValue(dataType, constExpression.value) };

			ir::Instr instruction{};
			instruction.op = ir::Op::Const;
			instruction.output = outputId;
			instruction.constVal = constExpression.value;
			context.Emit(currentBlock, std::move(instruction));
			return outputId;
		}

		[[nodiscard]] ValueId LowerVariableExpression(LoweringContext& context, BlockId currentBlock, const VarExpr& varExpression)
		{
			const Variable& variable{ varExpression.variable.get() };
			const auto existingId{ context.LookupVariable(variable.Name()) };
			if (existingId)
			{
				return *existingId;
			}

			// Variable accessed before explicit assignment — emit its initialiser as a constant.
			const ir::Constant initConstant{ std::visit([](auto value) -> ir::Constant { return value; }, variable.InitVariant()) };
			const ValueId outputId{ context.AllocValue(variable.Type()) };

			ir::Instr instruction{};
			instruction.op = ir::Op::Const;
			instruction.output = outputId;
			instruction.constVal = initConstant;
			context.Emit(currentBlock, std::move(instruction));
			context.SetVariable(variable.Name(), outputId);
			return outputId;
		}

		[[nodiscard]] ValueId
		LowerBinaryExpression(LoweringContext& context, BlockId currentBlock, const std::shared_ptr<BinExpr>& binaryExpression)
		{
			const ValueId leftValue{ LowerExpression(context, currentBlock, binaryExpression->leftOperand) };
			const ValueId rightValue{ LowerExpression(context, currentBlock, binaryExpression->rightOperand) };
			const ValueId outputId{ context.AllocValue(context.ValueAt(leftValue).type) };

			ir::Instr instruction{};
			instruction.op = BinOpToIrOp(binaryExpression->op);
			instruction.inputs = { leftValue, rightValue };
			instruction.output = outputId;
			context.Emit(currentBlock, std::move(instruction));
			return outputId;
		}

		[[nodiscard]] ValueId
		LowerUnaryExpression(LoweringContext& context, BlockId currentBlock, const std::shared_ptr<UnaryExpr>& unaryExpression)
		{
			const ValueId operandValue{ LowerExpression(context, currentBlock, unaryExpression->operand) };
			const ValueId outputId{ context.AllocValue(context.ValueAt(operandValue).type) };

			ir::Instr instruction{};
			instruction.op = (unaryExpression->op == UnaryOp::Neg) ? ir::Op::Neg : ir::Op::Not;
			instruction.inputs = { operandValue };
			instruction.output = outputId;
			context.Emit(currentBlock, std::move(instruction));
			return outputId;
		}

		[[nodiscard]] ValueId LowerExpression(LoweringContext& context, BlockId currentBlock, const ExprNode& expression)
		{
			return std::visit(
			    [&](auto&& node) -> ValueId {
				    using NodeType = std::decay_t<decltype(node)>;

				    if constexpr (std::is_same_v<NodeType, ConstExpr>)
				    {
					    return LowerConstantExpression(context, currentBlock, node);
				    }
				    else if constexpr (std::is_same_v<NodeType, VarExpr>)
				    {
					    return LowerVariableExpression(context, currentBlock, node);
				    }
				    else if constexpr (std::is_same_v<NodeType, std::shared_ptr<BinExpr>>)
				    {
					    return LowerBinaryExpression(context, currentBlock, node);
				    }
				    else
				    {
					    return LowerUnaryExpression(context, currentBlock, node);
				    }
			    },
			    expression);
		}

		[[nodiscard]] ValueId LowerOperand(LoweringContext& context, BlockId currentBlock, const Operand& operand)
		{
			return std::visit(
			    [&](auto&& value) -> ValueId {
				    using ValueType = std::decay_t<decltype(value)>;

				    if constexpr (std::is_same_v<ValueType, std::reference_wrapper<const Variable>>)
				    {
					    return LowerVariableExpression(context, currentBlock, VarExpr{ value });
				    }
				    else
				    {
					    return LowerConstantExpression(context, currentBlock, ConstExpr{ { value } });
				    }
			    },
			    operand);
		}

		[[nodiscard]] BlockId LowerAssignStatement(LoweringContext& context, BlockId currentBlock, const AssignStmt& statement)
		{
			const ValueId newValue{ LowerExpression(context, currentBlock, statement.value) };
			const auto slot{ context.LookupVariable(statement.target.get().Name()) };
			if (!slot)
			{
				throw std::logic_error("assignment to a variable of another function");
			}
			const ValueId canonicalSlot{ *slot };

			ir::Instr copyInstruction{};
			copyInstruction.op = ir::Op::Copy;
			copyInstruction.inputs = { newValue };
			copyInstruction.output = canonicalSlot;
			context.Emit(currentBlock, std::move(copyInstruction));
			return currentBlock;
		}

		[[nodiscard]] BlockId LowerWhileStatement(LoweringContext& context, BlockId currentBlock, const WhileStmt& statement)
		{
			const std::uint32_t loopIndex{ context.NextLoopIndex() };
			const BlockId conditionBlock{ context.AllocBlock("while_cond_" + std::to_string(loopIndex)) };
			const BlockId loopBodyBlock{ context.AllocBlock("while_body_" + std::to_string(loopIndex)) };
			const BlockId afterLoopBlock{ context.AllocBlock("while_after_" + std::to_string(loopIndex)) };

			// Unconditional jump from the current block into the condition check.
			ir::Instr jumpToCondition{};
			jumpToCondition.op = ir::Op::Jmp;
			jumpToCondition.trueTarget = conditionBlock;
			context.Emit(currentBlock, std::move(jumpToCondition));

			// Condition block: evaluate the loop guard, then branch.
			const ValueId leftValue{ LowerOperand(context, conditionBlock, statement.condition.leftOperand) };
			const ValueId rightValue{ LowerOperand(context, conditionBlock, statement.condition.rightOperand) };
			const ValueId conditionValue{ context.AllocValue(DataType::Bool) };

			ir::Instr compareInstruction{};
			compareInstruction.op = ir::Op::Cmp;
			compareInstruction.inputs = { leftValue, rightValue };
			compareInstruction.output = conditionValue;
			compareInstruction.cmpKind = statement.condition.comparisonKind;
			context.Emit(conditionBlock, std::move(compareInstruction));

			ir::Instr branchInstruction{};
			branchInstruction.op = ir::Op::BrTrue;
			branchInstruction.inputs = { conditionValue };
			branchInstruction.trueTarget = loopBodyBlock;
			branchInstruction.falseTarget = afterLoopBlock;
			context.Emit(conditionBlock, std::move(branchInstruction));

			// Body block: lower body statements, then loop back to the condition.
			const BlockId loopBodyEnd{ LowerStatements(context, loopBodyBlock, statement.body) };

			ir::Instr backEdgeJump{};
			backEdgeJump.op = ir::Op::Jmp;
			backEdgeJump.trueTarget = conditionBlock;
			context.Emit(loopBodyEnd, std::move(backEdgeJump));

			return afterLoopBlock;
		}

		[[nodiscard]] BlockId LowerIfStatement(LoweringContext& context, BlockId currentBlock, const IfStmt& statement)
		{
			const std::uint32_t ifIndex{ context.NextIfIndex() };
			const BlockId thenBlock{ context.AllocBlock("if_then_" + std::to_string(ifIndex)) };
			const BlockId elseBlock{ context.AllocBlock("if_else_" + std::to_string(ifIndex)) };
			const BlockId mergeBlock{ context.AllocBlock("if_merge_" + std::to_string(ifIndex)) };

			const ValueId leftValue{ LowerOperand(context, currentBlock, statement.condition.leftOperand) };
			const ValueId rightValue{ LowerOperand(context, currentBlock, statement.condition.rightOperand) };
			const ValueId conditionValue{ context.AllocValue(DataType::Bool) };

			ir::Instr compareInstruction{};
			compareInstruction.op = ir::Op::Cmp;
			compareInstruction.inputs = { leftValue, rightValue };
			compareInstruction.output = conditionValue;
			compareInstruction.cmpKind = statement.condition.comparisonKind;
			context.Emit(currentBlock, std::move(compareInstruction));

			ir::Instr branchInstruction{};
			branchInstruction.op = ir::Op::BrTrue;
			branchInstruction.inputs = { conditionValue };
			branchInstruction.trueTarget = thenBlock;
			branchInstruction.falseTarget = elseBlock;
			context.Emit(currentBlock, std::move(branchInstruction));

			const BlockId thenBlockEnd{ LowerStatements(context, thenBlock, statement.thenBody) };

			ir::Instr thenMergeJump{};
			thenMergeJump.op = ir::Op::Jmp;
			thenMergeJump.trueTarget = mergeBlock;
			context.Emit(thenBlockEnd, std::move(thenMergeJump));

			const BlockId elseBlockEnd{ LowerStatements(context, elseBlock, statement.elseBody) };

			ir::Instr elseMergeJump{};
			elseMergeJump.op = ir::Op::Jmp;
			elseMergeJump.trueTarget = mergeBlock;
			context.Emit(elseBlockEnd, std::move(elseMergeJump));

			return mergeBlock;
		}

		[[nodiscard]] BlockId LowerReturnStatement(LoweringContext& context, BlockId currentBlock, const ReturnStmt& statement)
		{
			ir::Instr returnInstruction{};
			returnInstruction.op = ir::Op::Ret;

			if (statement.value)
			{
				const ValueId returnValue{ LowerExpression(context, currentBlock, *statement.value) };
				returnInstruction.inputs = { returnValue };
			}

			context.Emit(currentBlock, std::move(returnInstruction));
			return currentBlock;
		}

		[[nodiscard]] BlockId LowerCallStatement(LoweringContext& context, BlockId currentBlock, const CallStmt& statement)
		{
			std::vector<ValueId> argumentIds{};
			argumentIds.reserve(statement.arguments.size());

			for (const auto& argument : statement.arguments)
			{
				argumentIds.push_back(LowerExpression(context, currentBlock, argument));
			}

			ir::Instr callInstruction{};
			callInstruction.op = ir::Op::Call;
			callInstruction.callee = statement.callee;
			callInstruction.inputs = std::move(argumentIds);
			context.Emit(currentBlock, std::move(callInstruction));
			return currentBlock;
		}

		[[nodiscard]] BlockId LowerStatement(LoweringContext& context, BlockId currentBlock, const Stmt& statement)
		{
			return std::visit(
			    [&](auto&& node) -> BlockId {
				    using NodeType = std::decay_t<decltype(node)>;

				    if constexpr (std::is_same_v<NodeType, AssignStmt>)
				    {
					    return LowerAssignStatement(context, currentBlock, node);
				    }
				    else if constexpr (std::is_same_v<NodeType, WhileStmt>)
				    {
					    return LowerWhileStatement(context, currentBlock, node);
				    }
				    else if constexpr (std::is_same_v<NodeType, IfStmt>)
				    {
					    return LowerIfStatement(context, currentBlock, node);
				    }
				    else if constexpr (std::is_same_v<NodeType, ReturnStmt>)
				    {
					    return LowerReturnStatement(context, currentBlock, node);
				    }
				    else
				    {
					    return LowerCallStatement(context, currentBlock, node);
				    }
			    },
			    statement.Node());
		}

		BlockId LowerStatements(LoweringContext& context, BlockId currentBlock, std::span<const Stmt> statements)
		{
			for (const auto& statement : statements)
			{
				currentBlock = LowerStatement(context, currentBlock, statement);
			}
			return currentBlock;
		}

		[[nodiscard]] std::unordered_set<std::string> ImmediatelyAssignedVariables(std::span<const Stmt> statements)
		{
			std::unordered_set<std::string> result{};
			for (const auto& stmt : statements)
			{
				if (!std::holds_alternative<AssignStmt>(stmt.Node()))
				{
					break;
				}
				result.insert(std::string{ std::get<AssignStmt>(stmt.Node()).target.get().Name() });
			}
			return result;
		}

		[[nodiscard]] ir::Function LowerFunction(const Function& function, DiagnosticBag& diagnostics)
		{
			ir::Function irFunction{};
			irFunction.name = std::string(function.Name());
			irFunction.blocks.reserve(function.Statements().size() + 1U);
			irFunction.values.reserve((function.Variables().size() * 2U) + function.Statements().size());

			LoweringContext context{ irFunction, function.Variables().size(), diagnostics };

			const BlockId entryBlock{ context.AllocBlock("entry") };
			context.BlockAt(entryBlock).instrs.reserve((function.Variables().size() * 2U) + function.Statements().size());

			const auto immediatelyAssigned{ ImmediatelyAssignedVariables(function.Statements()) };

			for (const auto& variable : function.Variables())
			{
				const ir::Constant initialConstant{
					std::visit([](auto value) -> ir::Constant { return value; }, variable->InitVariant())
				};
				const bool skipInitCopy{ immediatelyAssigned.contains(std::string{ variable->Name() }) };

				if (skipInitCopy)
				{
					// The first statement is an explicit assign, so the canonical slot will
					// be written before it is read. Skip emitting the init Const + Copy pair;
					// DCE would remove them anyway, but skipping avoids allocating the values.
					const ValueId canonicalSlotId{ context.AllocValue(variable->Type(), std::nullopt) };
					context.SetVariable(variable->Name(), canonicalSlotId);
				}
				else
				{
					// General case: emit an immutable Const (for ConstFolding propagation)
					// and a mutable canonical slot Copy (so mutations are not folded away).
					const ValueId initConstantId{ context.AllocValue(variable->Type(), initialConstant) };

					ir::Instr constInstruction{};
					constInstruction.op = ir::Op::Const;
					constInstruction.output = initConstantId;
					constInstruction.constVal = initialConstant;
					context.Emit(entryBlock, std::move(constInstruction));

					const ValueId canonicalSlotId{ context.AllocValue(variable->Type(), std::nullopt) };

					ir::Instr copyInstruction{};
					copyInstruction.op = ir::Op::Copy;
					copyInstruction.inputs = { initConstantId };
					copyInstruction.output = canonicalSlotId;
					context.Emit(entryBlock, std::move(copyInstruction));

					context.SetVariable(variable->Name(), canonicalSlotId);
				}
			}

			LowerStatements(context, entryBlock, function.Statements());

			irFunction.RebuildBlockIndex();
			return irFunction;
		}
	} // namespace

	ir::Module Lower(std::string_view moduleName, std::span<const std::unique_ptr<Function>> functions, DiagnosticBag& diagnostics)
	{
		ir::Module module{};
		module.name = std::string(moduleName);
		module.functions.reserve(functions.size());

		for (const auto& function : functions) { module.functions.push_back(LowerFunction(*function, diagnostics)); }

		return module;
	}
} // namespace asmstudio
