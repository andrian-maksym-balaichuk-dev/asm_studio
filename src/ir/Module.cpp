#include <asmstudio/ir/Module.h>

#include <algorithm>

namespace asmstudio::ir
{
namespace
{
    template <typename Self>
    auto findBlockIn(Self& function, const BlockId blockId) noexcept -> decltype(function.blocks.data())
    {
        if (!function.blockIndex.empty())
        {
            const auto it{ function.blockIndex.find(blockId.value) };
            if ((it == function.blockIndex.end()) || (it->second >= function.blocks.size()))
            {
                return nullptr;
            }
            return &function.blocks[it->second];
        }
        const auto it{ std::ranges::find(function.blocks, blockId, &Block::id) };
        return (it != function.blocks.end()) ? &*it : nullptr;
    }
} // namespace

const Block* Function::findBlock(const BlockId blockId) const noexcept
{
    return findBlockIn(*this, blockId);
}

Block* Function::findBlock(const BlockId blockId) noexcept
{
    return findBlockIn(*this, blockId);
}

void Function::rebuildBlockIndex()
{
    blockIndex.clear();
    blockIndex.reserve(blocks.size());
    for (std::size_t i{ 0 }; i < blocks.size(); ++i)
    {
        blockIndex.emplace(blocks[i].id.value, i);
    }
}

const Function* Module::findFunction(std::string_view functionName) const noexcept
{
    const auto it{ std::ranges::find(functions, functionName, &Function::name) };
    return (it != functions.end()) ? &*it : nullptr;
}

Function* Module::findFunction(std::string_view functionName) noexcept
{
    const auto it{ std::ranges::find(functions, functionName, &Function::name) };
    return (it != functions.end()) ? &*it : nullptr;
}
} // namespace asmstudio::ir
