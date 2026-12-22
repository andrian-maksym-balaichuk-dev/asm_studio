// Build a program with the C++ API, optimize it and run it.
#include <asmstudio/dsl/Program.h>
#include <asmstudio/engine/Session.h>

#include <cstdint>
#include <print>

int main()
{
	using namespace asmstudio;

	Program program{ "demo" };
	Function& sum{ program.CreateFunction("sum") };
	Variable& index{ sum.CreateInt("i", 0) };
	Variable& total{ sum.CreateInt("total", 0) };
	sum.WhileLoop(index < std::int64_t{ 10 }, [&] {
		sum.Assign(total, Add(Expr(total), Expr(index)));
		sum.Assign(index, Add(Expr(index), Expr(std::int64_t{ 1 })));
	});
	sum.Return(Expr(total));

	auto module{ program.Build() };
	if (!module)
	{
		std::print("{}", module.error().ToString());
		return 1;
	}

	engine::Session session{ std::move(*module) };
	session.Optimize(OptimizationLevel::Aggressive);
	std::print("{}", session.Assembly(engine::Target::Pseudo));

	const auto result{ session.Run("sum") };
	if (!result)
	{
		std::println("error: {}", SimErrorName(result.error()));
		return 1;
	}
	std::println("sum returned {}", engine::ValueText(result->value));
}
