#pragma once

#include <expected>
#include <asmstudio/ir/Module.h>
#include <asmstudio/sim/SimState.h>

#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace asmstudio
{

enum class SimError
{
    DivisionByZero,
    UnknownFunction,
    StackOverflow,
    TypeMismatch,
    UnreachableInstruction,
    MaxStepsExceeded,
};

[[nodiscard]] constexpr std::string_view simErrorName(SimError e) noexcept
{
    switch (e)
    {
    case SimError::DivisionByZero: return "division by zero";
    case SimError::UnknownFunction: return "unknown function";
    case SimError::StackOverflow: return "stack overflow";
    case SimError::TypeMismatch: return "type mismatch";
    case SimError::UnreachableInstruction: return "unreachable instruction";
    case SimError::MaxStepsExceeded: return "max steps exceeded";
    }
    return "unknown error";
}

// The position before one executed instruction.
struct TraceStep
{
    std::size_t step{};
    std::string function;
    BlockId block{};
    std::size_t pc{};
};

class Simulator
{
public:
    static constexpr std::size_t kDefaultMaxSteps{ 100'000 };
    static constexpr std::size_t kDefaultMaxCallDepth{ 64 };

    explicit Simulator(const ir::Module& module, std::size_t maxSteps = kDefaultMaxSteps, std::size_t maxCallDepth = kDefaultMaxCallDepth);

    [[nodiscard]] std::expected<std::optional<RegValue>, SimError> run(std::string_view functionName);

    [[nodiscard]] std::expected<bool, SimError> step();

    void rewind(std::size_t steps = 1);
    [[nodiscard]] std::vector<TraceStep> trace() const;
    void reset();

    [[nodiscard]] const SimState& state() const noexcept
    {
        return m_state;
    }
    [[nodiscard]] std::size_t stepCount() const noexcept
    {
        return m_stepCount;
    }
    [[nodiscard]] bool done() const noexcept
    {
        return m_done;
    }

private:
    struct FunctionCache
    {
        const ir::Function* function{ nullptr };
        std::unordered_map<BlockId, std::size_t, ir::BlockIdHash> blockIndexById{};
    };

    using StepResult = std::expected<bool, SimError>;
    using ValueResult = std::expected<RegValue, SimError>;

    [[nodiscard]] StepResult stepOne();

    [[nodiscard]] StepResult handleConstOp(SimFrame& frame, const ir::Instr& instr);
    [[nodiscard]] StepResult handleCopyOp(SimFrame& frame, const ir::Instr& instr, const ir::Function& function);
    [[nodiscard]] StepResult handleBinaryOp(SimFrame& frame, const ir::Instr& instr, const ir::Function& function);
    [[nodiscard]] StepResult handleUnaryOp(SimFrame& frame, const ir::Instr& instr, const ir::Function& function);
    [[nodiscard]] StepResult handleCmpOp(SimFrame& frame, const ir::Instr& instr, const ir::Function& function);
    [[nodiscard]] StepResult handleJumpOp(SimFrame& frame, const ir::Instr& instr);
    [[nodiscard]] StepResult handleBranchOp(SimFrame& frame, const ir::Instr& instr, const ir::Function& function);
    [[nodiscard]] StepResult handleCallOp(SimFrame& frame, const ir::Instr& instr);
    [[nodiscard]] StepResult handleRetOp(SimFrame& frame, const ir::Instr& instr, const ir::Function& function);

    [[nodiscard]] ValueResult readValue(const SimFrame& frame, const ir::Function& function, ValueId valueId) const;
    static void writeValue(SimFrame& frame, ValueId id, RegValue val);

    [[nodiscard]] const FunctionCache* findFunctionCache(std::string_view name) const noexcept;
    [[nodiscard]] const ir::Block* findBlock(const FunctionCache& cache, BlockId id) const noexcept;

    const ir::Module& m_module;
    std::size_t m_maxSteps;
    std::size_t m_maxCallDepth;
    std::unordered_map<std::string_view, FunctionCache> m_functionCache{};
    SimState m_state{};
    std::vector<SimState> m_history{}; // snapshots for time-travel
    std::vector<RegValue> m_trace{};   // return values per call
    bool m_done{ true };
    std::size_t m_stepCount{ 0 };
};
} // namespace asmstudio
