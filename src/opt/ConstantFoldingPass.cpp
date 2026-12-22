#include <asmstudio/support/Overloaded.h>
#include <asmstudio/opt/Optimizer.h>

#include <optional>

namespace asmstudio
{
namespace
{

[[nodiscard]] bool isFoldableOp(ir::Op opcode) noexcept
{
    switch (opcode)
    {
    case ir::Op::Add:
    case ir::Op::Sub:
    case ir::Op::Mul:
    case ir::Op::Div:
    case ir::Op::Mod:
    case ir::Op::And:
    case ir::Op::Or:
    case ir::Op::Xor:
    case ir::Op::Neg:
    case ir::Op::Not:
    case ir::Op::Cmp: return true;
    default: return false;
    }
}

[[nodiscard]] bool allInputsAreConstant(const ir::Instr& instruction, const ir::Function& function) noexcept
{
    if (instruction.inputs.empty())
    {
        return false;
    }
    for (const auto inputId : instruction.inputs)
    {
        if (inputId.value >= function.values.size() || !function.values[inputId.value].constant)
        {
            return false;
        }
    }
    return true;
}

[[nodiscard]] std::optional<ir::Constant> foldCmp(CmpKind kind, int64_t leftValue, int64_t rightValue) noexcept
{
    switch (kind)
    {
    case CmpKind::Lt: return bool{ leftValue < rightValue };
    case CmpKind::Le: return bool{ leftValue <= rightValue };
    case CmpKind::Eq: return bool{ leftValue == rightValue };
    case CmpKind::Ne: return bool{ leftValue != rightValue };
    case CmpKind::Ge: return bool{ leftValue >= rightValue };
    case CmpKind::Gt: return bool{ leftValue > rightValue };
    }
    return std::nullopt;
}

[[nodiscard]] std::optional<ir::Constant>
foldBinaryInt(ir::Op opcode, int64_t leftValue, int64_t rightValue, std::optional<CmpKind> cmpKind) noexcept
{
    switch (opcode)
    {
    case ir::Op::Add: return leftValue + rightValue;
    case ir::Op::Sub: return leftValue - rightValue;
    case ir::Op::Mul: return leftValue * rightValue;
    case ir::Op::Div: return (rightValue != 0) ? std::optional<ir::Constant>{ leftValue / rightValue } : std::nullopt;
    case ir::Op::Mod: return (rightValue != 0) ? std::optional<ir::Constant>{ leftValue % rightValue } : std::nullopt;
    case ir::Op::And: return leftValue & rightValue;
    case ir::Op::Or: return leftValue | rightValue;
    case ir::Op::Xor: return leftValue ^ rightValue;
    case ir::Op::Cmp: return cmpKind ? foldCmp(*cmpKind, leftValue, rightValue) : std::nullopt;
    default: return std::nullopt;
    }
}

[[nodiscard]] std::optional<ir::Constant> foldUnary(ir::Op opcode, const ir::Constant& operand) noexcept
{
    switch (opcode)
    {
    case ir::Op::Neg:
        return std::visit(
            Overloaded{
                [](int64_t v) noexcept -> ir::Constant { return -v; },
                [](uint64_t v) noexcept -> ir::Constant { return static_cast<uint64_t>(-static_cast<int64_t>(v)); },
                [](double v) noexcept -> ir::Constant { return -v; },
                [](bool v) noexcept -> ir::Constant { return !v; },
            },
            operand);
    case ir::Op::Not:
        return std::visit(
            Overloaded{
                [](int64_t v) noexcept -> ir::Constant { return ~v; },
                [](uint64_t v) noexcept -> ir::Constant { return ~v; },
                [](double) noexcept -> ir::Constant { return double{ 0 }; },
                [](bool v) noexcept -> ir::Constant { return !v; },
            },
            operand);
    default:
        return std::nullopt;
    }
}
} // namespace

[[nodiscard]] bool ConstantFolding::run(ir::Function& function) const
{
    static constexpr std::size_t kBinaryInputCount{ 2 };

    bool changed{ false };

    for (auto& block : function.blocks)
    {
        for (auto& instruction : block.instrs)
        {
            if (!allInputsAreConstant(instruction, function) || !instruction.output)
            {
                continue;
            }
            if (!isFoldableOp(instruction.op))
            {
                continue;
            }

            if (instruction.inputs.size() == kBinaryInputCount)
            {
                const ir::Constant& leftConstant{ *function.values[instruction.inputs[0].value].constant };
                const ir::Constant& rightConstant{ *function.values[instruction.inputs[1].value].constant };

                if (std::holds_alternative<int64_t>(leftConstant) && std::holds_alternative<int64_t>(rightConstant))
                {
                    const int64_t leftValue{ std::get<int64_t>(leftConstant) };
                    const int64_t rightValue{ std::get<int64_t>(rightConstant) };
                    const auto foldedConstant{ foldBinaryInt(instruction.op, leftValue, rightValue, instruction.cmpKind) };

                    if (foldedConstant)
                    {
                        function.values[instruction.output->value].constant = foldedConstant;
                        instruction.op = ir::Op::Const;
                        instruction.constVal = foldedConstant;
                        instruction.cmpKind = std::nullopt;
                        instruction.inputs.clear();
                        changed = true;
                    }
                }
            }
            else if (instruction.inputs.size() == 1)
            {
                const ir::Constant& operand{ *function.values[instruction.inputs[0].value].constant };
                const auto foldedConstant{ foldUnary(instruction.op, operand) };

                if (foldedConstant)
                {
                    function.values[instruction.output->value].constant = foldedConstant;
                    instruction.op = ir::Op::Const;
                    instruction.constVal = foldedConstant;
                    instruction.inputs.clear();
                    changed = true;
                }
            }
        }
    }
    return changed;
}
} // namespace asmstudio
