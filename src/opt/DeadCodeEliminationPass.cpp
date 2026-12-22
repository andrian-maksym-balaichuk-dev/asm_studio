#include <vector>
#include <asmstudio/opt/Optimizer.h>

#include <unordered_set>

namespace asmstudio
{
namespace
{
[[nodiscard]] bool isNonElidableOp(ir::Op opcode) noexcept
{
    switch (opcode)
    {
    case ir::Op::Ret:
    case ir::Op::Jmp:
    case ir::Op::BrTrue:
    case ir::Op::Call:
    case ir::Op::Store: return true;
    default: return false;
    }
}

[[nodiscard]] std::unordered_set<std::uint32_t> collectUsedValueIds(const ir::Function& function)
{
    std::unordered_set<std::uint32_t> usedValueIds{};
    for (const auto& block : function.blocks)
    {
        for (const auto& instruction : block.instrs)
        {
            for (const auto inputId : instruction.inputs)
            {
                usedValueIds.insert(inputId.value);
            }
        }
    }
    return usedValueIds;
}
} // namespace

[[nodiscard]] bool DeadCodeElim::run(ir::Function& function) const
{
    const auto usedValueIds{ collectUsedValueIds(function) };

    bool changed{ false };

    for (auto& block : function.blocks)
    {
        const auto previousInstructionCount{ block.instrs.size() };

        std::erase_if(block.instrs, [&](const ir::Instr& instruction) {
            if (!instruction.output)
            {
                return false;
            }
            if (isNonElidableOp(instruction.op))
            {
                return false;
            }
            return usedValueIds.find(instruction.output->value) == usedValueIds.end();
        });

        if (block.instrs.size() != previousInstructionCount)
        {
            changed = true;
        }
    }
    return changed;
}
} // namespace asmstudio
