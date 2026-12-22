#include <asmstudio/support/Overloaded.h>
#include <span>
#include <asmstudio/dsl/Lowering.h>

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

    [[nodiscard]] ValueId allocValue(const DataType type, std::optional<ir::Constant> constant = {})
    {
        ValueId id{ m_nextValue++ };
        m_function.values.push_back(ir::Value{ type, constant });
        return id;
    }

    [[nodiscard]] BlockId allocBlock(std::string name)
    {
        const BlockId id{ m_nextBlock++ };
        const std::size_t index{ m_function.blocks.size() };
        m_function.blocks.push_back(ir::Block{ std::move(name), id, {} });
        m_blockIndex.emplace(id.value, index);
        return id;
    }

    [[nodiscard]] ir::Block& blockAt(const BlockId id)
    {
        const auto it{ m_blockIndex.find(id.value) };
        if (it == m_blockIndex.end() || it->second >= m_function.blocks.size())
        {
            throw std::logic_error("LoweringContext::blockAt: unknown block id");
        }
        return m_function.blocks[it->second];
    }

    [[nodiscard]] ir::Value& valueAt(const ValueId id) noexcept
    {
        return m_function.values[id.value];
    }

    void emit(const BlockId blockId, ir::Instr instruction)
    {
        blockAt(blockId).instrs.push_back(std::move(instruction));
    }

    void setVariable(std::string_view name, ValueId id)
    {
        m_variableTable.insert_or_assign(std::string{ name }, id);
    }

    [[nodiscard]] std::optional<ValueId> lookupVariable(std::string_view name) const
    {
        const auto it{ m_variableTable.find(std::string{ name }) };
        if (it != m_variableTable.end())
        {
            return it->second;
        }
        return std::nullopt;
    }

    [[nodiscard]] std::uint32_t nextLoopIndex() noexcept
    {
        return m_loopCount++;
    }
    [[nodiscard]] std::uint32_t nextIfIndex() noexcept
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

[[nodiscard]] ir::Op binOpToIROp(BinOp operation) noexcept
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

[[nodiscard]] DataType dataTypeFromConstant(const ir::Constant& constant) noexcept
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
BlockId lowerStatements(LoweringContext& context, BlockId currentBlock, std::span<const Stmt> statements);

[[nodiscard]] ValueId lowerExpression(LoweringContext& context, BlockId currentBlock, const ExprNode& expression);

[[nodiscard]] ValueId lowerConstantExpression(LoweringContext& context, BlockId currentBlock, const ConstExpr& constExpression)
{
    const DataType dataType{ dataTypeFromConstant(constExpression.value) };
    const ValueId outputId{ context.allocValue(dataType, constExpression.value) };

    ir::Instr instruction{};
    instruction.op = ir::Op::Const;
    instruction.output = outputId;
    instruction.constVal = constExpression.value;
    context.emit(currentBlock, std::move(instruction));
    return outputId;
}

[[nodiscard]] ValueId lowerVariableExpression(LoweringContext& context, BlockId currentBlock, const VarExpr& varExpression)
{
    const Variable& variable{ varExpression.variable.get() };
    const auto existingId{ context.lookupVariable(variable.name()) };
    if (existingId)
    {
        return *existingId;
    }

    // Variable accessed before explicit assignment — emit its initialiser as a constant.
    const ir::Constant initConstant{ std::visit([](auto value) -> ir::Constant { return value; }, variable.initVariant()) };
    const ValueId outputId{ context.allocValue(variable.type()) };

    ir::Instr instruction{};
    instruction.op = ir::Op::Const;
    instruction.output = outputId;
    instruction.constVal = initConstant;
    context.emit(currentBlock, std::move(instruction));
    context.setVariable(variable.name(), outputId);
    return outputId;
}

[[nodiscard]] ValueId lowerBinaryExpression(LoweringContext& context, BlockId currentBlock, const std::shared_ptr<BinExpr>& binaryExpression)
{
    const ValueId leftValue{ lowerExpression(context, currentBlock, binaryExpression->leftOperand) };
    const ValueId rightValue{ lowerExpression(context, currentBlock, binaryExpression->rightOperand) };
    const ValueId outputId{ context.allocValue(context.valueAt(leftValue).type) };

    ir::Instr instruction{};
    instruction.op = binOpToIROp(binaryExpression->op);
    instruction.inputs = { leftValue, rightValue };
    instruction.output = outputId;
    context.emit(currentBlock, std::move(instruction));
    return outputId;
}

[[nodiscard]] ValueId lowerUnaryExpression(LoweringContext& context, BlockId currentBlock, const std::shared_ptr<UnaryExpr>& unaryExpression)
{
    const ValueId operandValue{ lowerExpression(context, currentBlock, unaryExpression->operand) };
    const ValueId outputId{ context.allocValue(context.valueAt(operandValue).type) };

    ir::Instr instruction{};
    instruction.op = (unaryExpression->op == UnaryOp::Neg) ? ir::Op::Neg : ir::Op::Not;
    instruction.inputs = { operandValue };
    instruction.output = outputId;
    context.emit(currentBlock, std::move(instruction));
    return outputId;
}

[[nodiscard]] ValueId lowerExpression(LoweringContext& context, BlockId currentBlock, const ExprNode& expression)
{
    return std::visit(
        [&](auto&& node) -> ValueId {
            using NodeType = std::decay_t<decltype(node)>;

            if constexpr (std::is_same_v<NodeType, ConstExpr>)
            {
                return lowerConstantExpression(context, currentBlock, node);
            }
            else if constexpr (std::is_same_v<NodeType, VarExpr>)
            {
                return lowerVariableExpression(context, currentBlock, node);
            }
            else if constexpr (std::is_same_v<NodeType, std::shared_ptr<BinExpr>>)
            {
                return lowerBinaryExpression(context, currentBlock, node);
            }
            else
            {
                return lowerUnaryExpression(context, currentBlock, node);
            }
        },
        expression);
}

[[nodiscard]] ValueId lowerOperand(LoweringContext& context, BlockId currentBlock, const Operand& operand)
{
    return std::visit(
        [&](auto&& value) -> ValueId {
            using ValueType = std::decay_t<decltype(value)>;

            if constexpr (std::is_same_v<ValueType, std::reference_wrapper<const Variable>>)
            {
                return lowerVariableExpression(context, currentBlock, VarExpr{ value });
            }
            else
            {
                return lowerConstantExpression(context, currentBlock, ConstExpr{ { value } });
            }
        },
        operand);
}

[[nodiscard]] BlockId lowerAssignStatement(LoweringContext& context, BlockId currentBlock, const AssignStmt& statement)
{
    const ValueId newValue{ lowerExpression(context, currentBlock, statement.value) };
    const ValueId canonicalSlot{ *context.lookupVariable(statement.target.get().name()) };

    ir::Instr copyInstruction{};
    copyInstruction.op = ir::Op::Copy;
    copyInstruction.inputs = { newValue };
    copyInstruction.output = canonicalSlot;
    context.emit(currentBlock, std::move(copyInstruction));
    return currentBlock;
}

[[nodiscard]] BlockId lowerWhileStatement(LoweringContext& context, BlockId currentBlock, const WhileStmt& statement)
{
    const std::uint32_t loopIndex{ context.nextLoopIndex() };
    const BlockId conditionBlock{ context.allocBlock("while_cond_" + std::to_string(loopIndex)) };
    const BlockId loopBodyBlock{ context.allocBlock("while_body_" + std::to_string(loopIndex)) };
    const BlockId afterLoopBlock{ context.allocBlock("while_after_" + std::to_string(loopIndex)) };

    // Unconditional jump from the current block into the condition check.
    ir::Instr jumpToCondition{};
    jumpToCondition.op = ir::Op::Jmp;
    jumpToCondition.trueTarget = conditionBlock;
    context.emit(currentBlock, std::move(jumpToCondition));

    // Condition block: evaluate the loop guard, then branch.
    const ValueId leftValue{ lowerOperand(context, conditionBlock, statement.condition.leftOperand) };
    const ValueId rightValue{ lowerOperand(context, conditionBlock, statement.condition.rightOperand) };
    const ValueId conditionValue{ context.allocValue(DataType::Bool) };

    ir::Instr compareInstruction{};
    compareInstruction.op = ir::Op::Cmp;
    compareInstruction.inputs = { leftValue, rightValue };
    compareInstruction.output = conditionValue;
    compareInstruction.cmpKind = statement.condition.comparisonKind;
    context.emit(conditionBlock, std::move(compareInstruction));

    ir::Instr branchInstruction{};
    branchInstruction.op = ir::Op::BrTrue;
    branchInstruction.inputs = { conditionValue };
    branchInstruction.trueTarget = loopBodyBlock;
    branchInstruction.falseTarget = afterLoopBlock;
    context.emit(conditionBlock, std::move(branchInstruction));

    // Body block: lower body statements, then loop back to the condition.
    const BlockId loopBodyEnd{ lowerStatements(context, loopBodyBlock, statement.body) };

    ir::Instr backEdgeJump{};
    backEdgeJump.op = ir::Op::Jmp;
    backEdgeJump.trueTarget = conditionBlock;
    context.emit(loopBodyEnd, std::move(backEdgeJump));

    return afterLoopBlock;
}

[[nodiscard]] BlockId lowerIfStatement(LoweringContext& context, BlockId currentBlock, const IfStmt& statement)
{
    const std::uint32_t ifIndex{ context.nextIfIndex() };
    const BlockId thenBlock{ context.allocBlock("if_then_" + std::to_string(ifIndex)) };
    const BlockId elseBlock{ context.allocBlock("if_else_" + std::to_string(ifIndex)) };
    const BlockId mergeBlock{ context.allocBlock("if_merge_" + std::to_string(ifIndex)) };

    const ValueId leftValue{ lowerOperand(context, currentBlock, statement.condition.leftOperand) };
    const ValueId rightValue{ lowerOperand(context, currentBlock, statement.condition.rightOperand) };
    const ValueId conditionValue{ context.allocValue(DataType::Bool) };

    ir::Instr compareInstruction{};
    compareInstruction.op = ir::Op::Cmp;
    compareInstruction.inputs = { leftValue, rightValue };
    compareInstruction.output = conditionValue;
    compareInstruction.cmpKind = statement.condition.comparisonKind;
    context.emit(currentBlock, std::move(compareInstruction));

    ir::Instr branchInstruction{};
    branchInstruction.op = ir::Op::BrTrue;
    branchInstruction.inputs = { conditionValue };
    branchInstruction.trueTarget = thenBlock;
    branchInstruction.falseTarget = elseBlock;
    context.emit(currentBlock, std::move(branchInstruction));

    const BlockId thenBlockEnd{ lowerStatements(context, thenBlock, statement.thenBody) };

    ir::Instr thenMergeJump{};
    thenMergeJump.op = ir::Op::Jmp;
    thenMergeJump.trueTarget = mergeBlock;
    context.emit(thenBlockEnd, std::move(thenMergeJump));

    const BlockId elseBlockEnd{ lowerStatements(context, elseBlock, statement.elseBody) };

    ir::Instr elseMergeJump{};
    elseMergeJump.op = ir::Op::Jmp;
    elseMergeJump.trueTarget = mergeBlock;
    context.emit(elseBlockEnd, std::move(elseMergeJump));

    return mergeBlock;
}

[[nodiscard]] BlockId lowerReturnStatement(LoweringContext& context, BlockId currentBlock, const ReturnStmt& statement)
{
    ir::Instr returnInstruction{};
    returnInstruction.op = ir::Op::Ret;

    if (statement.value)
    {
        const ValueId returnValue{ lowerExpression(context, currentBlock, *statement.value) };
        returnInstruction.inputs = { returnValue };
    }

    context.emit(currentBlock, std::move(returnInstruction));
    return currentBlock;
}

[[nodiscard]] BlockId lowerCallStatement(LoweringContext& context, BlockId currentBlock, const CallStmt& statement)
{
    std::vector<ValueId> argumentIds{};
    argumentIds.reserve(statement.arguments.size());

    for (const auto& argument : statement.arguments)
    {
        argumentIds.push_back(lowerExpression(context, currentBlock, argument));
    }

    ir::Instr callInstruction{};
    callInstruction.op = ir::Op::Call;
    callInstruction.callee = statement.callee;
    callInstruction.inputs = std::move(argumentIds);
    context.emit(currentBlock, std::move(callInstruction));
    return currentBlock;
}

[[nodiscard]] BlockId lowerStatement(LoweringContext& context, BlockId currentBlock, const Stmt& statement)
{
    return std::visit(
        [&](auto&& node) -> BlockId {
            using NodeType = std::decay_t<decltype(node)>;

            if constexpr (std::is_same_v<NodeType, AssignStmt>)
            {
                return lowerAssignStatement(context, currentBlock, node);
            }
            else if constexpr (std::is_same_v<NodeType, WhileStmt>)
            {
                return lowerWhileStatement(context, currentBlock, node);
            }
            else if constexpr (std::is_same_v<NodeType, IfStmt>)
            {
                return lowerIfStatement(context, currentBlock, node);
            }
            else if constexpr (std::is_same_v<NodeType, ReturnStmt>)
            {
                return lowerReturnStatement(context, currentBlock, node);
            }
            else
            {
                return lowerCallStatement(context, currentBlock, node);
            }
        },
        statement.variant());
}

BlockId lowerStatements(LoweringContext& context, BlockId currentBlock, std::span<const Stmt> statements)
{
    for (const auto& statement : statements)
    {
        currentBlock = lowerStatement(context, currentBlock, statement);
    }
    return currentBlock;
}

[[nodiscard]] std::unordered_set<std::string> immediatelyAssignedVariables(std::span<const Stmt> statements)
{
    std::unordered_set<std::string> result{};
    for (const auto& stmt : statements)
    {
        if (!std::holds_alternative<AssignStmt>(stmt.variant()))
        {
            break;
        }
        result.insert(std::string{ std::get<AssignStmt>(stmt.variant()).target.get().name() });
    }
    return result;
}

[[nodiscard]] ir::Function lowerFunction(const Function& function, DiagnosticBag& diagnostics)
{
    ir::Function irFunction{};
    irFunction.name = std::string(function.name());
    irFunction.blocks.reserve(function.statements().size() + 1U);
    irFunction.values.reserve((function.variables().size() * 2U) + function.statements().size());

    LoweringContext context{ irFunction, function.variables().size(), diagnostics };

    const BlockId entryBlock{ context.allocBlock("entry") };
    context.blockAt(entryBlock).instrs.reserve((function.variables().size() * 2U) + function.statements().size());

    const auto immediatelyAssigned{ immediatelyAssignedVariables(function.statements()) };

    for (const auto& variable : function.variables())
    {
        const ir::Constant initialConstant{ std::visit([](auto value) -> ir::Constant { return value; }, variable->initVariant()) };
        const bool skipInitCopy{ immediatelyAssigned.count(std::string{ variable->name() }) > 0 };

        if (skipInitCopy)
        {
            // The first statement is an explicit assign, so the canonical slot will
            // be written before it is read. Skip emitting the init Const + Copy pair;
            // DCE would remove them anyway, but skipping avoids allocating the values.
            const ValueId canonicalSlotId{ context.allocValue(variable->type(), std::nullopt) };
            context.setVariable(variable->name(), canonicalSlotId);
        }
        else
        {
            // General case: emit an immutable Const (for ConstFolding propagation)
            // and a mutable canonical slot Copy (so mutations are not folded away).
            const ValueId initConstantId{ context.allocValue(variable->type(), initialConstant) };

            ir::Instr constInstruction{};
            constInstruction.op = ir::Op::Const;
            constInstruction.output = initConstantId;
            constInstruction.constVal = initialConstant;
            context.emit(entryBlock, std::move(constInstruction));

            const ValueId canonicalSlotId{ context.allocValue(variable->type(), std::nullopt) };

            ir::Instr copyInstruction{};
            copyInstruction.op = ir::Op::Copy;
            copyInstruction.inputs = { initConstantId };
            copyInstruction.output = canonicalSlotId;
            context.emit(entryBlock, std::move(copyInstruction));

            context.setVariable(variable->name(), canonicalSlotId);
        }
    }

    lowerStatements(context, entryBlock, function.statements());

    irFunction.rebuildBlockIndex();
    return irFunction;
}
} // namespace

ir::Module lower(std::string_view moduleName, std::span<const std::unique_ptr<Function>> functions, DiagnosticBag& diagnostics)
{
    ir::Module module{};
    module.name = std::string(moduleName);
    module.functions.reserve(functions.size());

    for (const auto& function : functions)
    {
        module.functions.push_back(lowerFunction(*function, diagnostics));
    }

    return module;
}
} // namespace asmstudio
