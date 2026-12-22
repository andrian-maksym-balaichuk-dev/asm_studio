#include <print>
#include <asmstudio/asmstudio.hpp>

#include <iostream>

constexpr auto kSumLoop = asmstudio::asm_parse<R"(
    mov r0, 0
    mov r1, 0
loop:
    cmp r0, 10
    jge done
    add r1, r0
    add r0, 1
    jmp loop
done:
    ret
)">();

static_assert(kSumLoop.ok(), "Inline assembly must be valid");
static_assert(kSumLoop.instructionCount() == 8u, "Expected 8 instructions");
static_assert(kSumLoop.labelCount() == 2u, "Expected 2 labels");

namespace
{
void printSeparator(std::string_view title)
{
    std::println("\n{:=<60}", "");
    std::println("  {}", title);
    std::println("{:=<60}", "");
}
} // namespace

int main()
{
    std::println("=== AsmStudio v0.2.0 — Full Feature Demo ===\n");

    printSeparator("Compile-Time Assembly Parser");
    std::println("Parsed at compile time (consteval):");
    std::println("  instructions : {}", kSumLoop.instructionCount());
    std::println("  labels       : {}", kSumLoop.labelCount());
    std::println("  ok           : {}", kSumLoop.ok());

    printSeparator("OOP DSL Program Builder");

    asmstudio::Program studio{ "demo" };

    // --- Function: sum(0..9) via while loop ---
    auto& sumFunction{ studio.createFunction("sum") };
    auto& index{ sumFunction.createInt("i", 0) };
    auto& total{ sumFunction.createInt("total", 0) };

    sumFunction.assign(index, asmstudio::expr(int64_t(0)));
    sumFunction.assign(total, asmstudio::expr(int64_t(0)));

    sumFunction.whileLoop(index < int64_t(10), [&] {
        sumFunction.assign(total, asmstudio::add(asmstudio::expr(total), asmstudio::expr(index)));
        sumFunction.assign(index, asmstudio::add(asmstudio::expr(index), asmstudio::expr(int64_t(1))));
    });
    sumFunction.ret(asmstudio::expr(total));

    // --- Function: abs(x) using if/else ---
    auto& absoluteValueFunction{ studio.createFunction("abs_val") };
    auto& inputValue{ absoluteValueFunction.createInt("x", 0) };
    absoluteValueFunction.assign(inputValue, asmstudio::expr(int64_t(-5)));
    absoluteValueFunction.ifElse(
        inputValue < int64_t(0),
        [&] { absoluteValueFunction.assign(inputValue, asmstudio::neg(asmstudio::expr(inputValue))); },
        [&] { /* x already positive */ });
    absoluteValueFunction.ret(asmstudio::expr(inputValue));

    // --- Function: factorial (loop) ---
    auto& factorialFunction{ studio.createFunction("factorial") };
    auto& currentFactor{ factorialFunction.createInt("n", 0) };
    auto& factorialResult{ factorialFunction.createInt("result", 0) };
    factorialFunction.assign(currentFactor, asmstudio::expr(int64_t(6)));
    factorialFunction.assign(factorialResult, asmstudio::expr(int64_t(1)));
    factorialFunction.whileLoop(currentFactor > int64_t(1), [&] {
        factorialFunction.assign(factorialResult, asmstudio::mul(asmstudio::expr(factorialResult), asmstudio::expr(currentFactor)));
        factorialFunction.assign(currentFactor, asmstudio::sub(asmstudio::expr(currentFactor), asmstudio::expr(int64_t(1))));
    });
    factorialFunction.ret(asmstudio::expr(factorialResult));

    std::println("Functions defined: {}", studio.functions().size());
    for (const auto& function : studio.functions())
    {
        std::println(
            "  '{}' — {} variable(s), {} statement(s)", function->name(), function->variables().size(),
            function->statements().size());
    }

    printSeparator("IR Lowering");
    studio.build();

    if (studio.diagnostics().hasErrors())
    {
        std::println("Build errors:");
        studio.diagnostics().print(std::cout);
        return 1;
    }
    std::println("Build OK. IR module: '{}'", studio.irModule().name);
    std::println("IR functions: {}", studio.irModule().functions.size());
    for (const auto& function : studio.irModule().functions)
    {
        std::println(
            "  '{}' — {} blocks, {} values", function.name, function.blocks.size(), function.values.size());
    }

    printSeparator("Pseudo-Assembly Output");
    studio.showAssembly();

    printSeparator("Optimizer");
    studio.optimize(asmstudio::OptimizationLevel::Aggressive);
    std::println("Optimization complete (aggressive level).");
    for (const auto& function : studio.irModule().functions)
    {
        std::println(
            "  '{}' — {} blocks, {} values after optimization", function.name, function.blocks.size(), function.values.size());
    }

    printSeparator("Simulator");
    std::println("Running 'sum':");
    studio.simulate("sum");

    std::println("\nRunning 'abs_val':");
    studio.simulate("abs_val");

    std::println("\nRunning 'factorial':");
    studio.simulate("factorial");

    printSeparator("Explain Mode");
    studio.explain("sum");
    studio.explain("abs_val");
    studio.explain("factorial");

    printSeparator("Control Flow Graph (DOT)");
    studio.showControlFlow();

    std::println("\n=== Demo complete ===");
    return 0;
}
