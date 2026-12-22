#pragma once

#include <asmstudio/support/Types.h>
#include <asmstudio/ir/Module.h>
#include <asmstudio/opt/Pass.h>

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace asmstudio
{
struct PassEntry
{
    std::string name;
    std::function<bool(ir::Function&)> run;
};

class Optimizer
{
public:
    // Register an optimisation pass. Constrained by Pass concept (C++20)
    // or IsPassV trait (C++17).
    template <Pass P>
    void addPass(P pass)
    {
        m_passes.push_back({ std::string{ pass.name() }, [passImpl = std::move(pass)](ir::Function& function) mutable {
                                return passImpl.run(function);
                            } });
    }

    [[nodiscard]] bool run(ir::Function& function) const;
    [[nodiscard]] bool run(ir::Module& module) const;

    void setLevel(OptimizationLevel level);

    [[nodiscard]] std::size_t passCount() const noexcept
    {
        return m_passes.size();
    }

    [[nodiscard]] const std::vector<std::string_view>& lastFiredPasses() const noexcept
    {
        return m_lastFiredPasses;
    }

private:
    [[nodiscard]] bool runFixpoint(ir::Function& function, std::vector<std::string_view>* fired) const;

    std::vector<PassEntry> m_passes;
    mutable std::vector<std::string_view> m_lastFiredPasses;
};

struct ConstantFolding
{
    [[nodiscard]] static constexpr std::string_view name() noexcept
    {
        return "constant-folding";
    }
    [[nodiscard]] bool run(ir::Function& function) const;
};
struct DeadCodeElim
{
    [[nodiscard]] static constexpr std::string_view name() noexcept
    {
        return "dead-code-elim";
    }
    [[nodiscard]] bool run(ir::Function& function) const;
};
struct UnreachableBlockElim
{
    [[nodiscard]] static constexpr std::string_view name() noexcept
    {
        return "unreachable-block-elim";
    }
    [[nodiscard]] bool run(ir::Function& function) const;
};
struct JumpSimplification
{
    [[nodiscard]] static constexpr std::string_view name() noexcept
    {
        return "jump-simplification";
    }
    [[nodiscard]] bool run(ir::Function& function) const;
};

[[nodiscard]] Optimizer makeOptimizer(OptimizationLevel level);

} // namespace asmstudio
