#include <asmstudio/engine/Session.h>

#include <chrono>
#include <print>

int main()
{
	using namespace asmstudio;
	constexpr int Rounds{ 1'000 };
	constexpr std::string_view Source{ "loop:\n cmp r0, 100\n jge done\n add r1, r0\n add r0, 1\n jmp loop\ndone:\n "
		                               "ret r1" };

	const auto start{ std::chrono::steady_clock::now() };
	for (int round{ 0 }; round < Rounds; ++round)
	{
		auto session{ engine::Session::FromText(Source) };
		if (!session)
		{
			return 1;
		}
		session->Optimize(OptimizationLevel::Aggressive);
		if (!session->Run("main"))
		{
			return 1;
		}
	}
	const std::chrono::duration<double, std::micro> elapsed{ std::chrono::steady_clock::now() - start };
	std::println("lower + optimize + run: {:.1f} us", elapsed.count() / Rounds);
}
