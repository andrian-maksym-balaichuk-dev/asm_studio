#pragma once

#include <asmstudio/ir/Module.h>
#include <asmstudio/opt/Pass.h>
#include <asmstudio/support/Types.h>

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
		void AddPass(P pass)
		{
			m_passes.push_back({ std::string{ pass.Name() }, [passImpl = std::move(pass)](ir::Function& function) mutable {
				                    return passImpl.Run(function);
			                    } });
		}

		[[nodiscard]] bool Run(ir::Function& function) const;
		[[nodiscard]] bool Run(ir::Module& module) const;

		void SetLevel(OptimizationLevel level);

		[[nodiscard]] std::size_t PassCount() const noexcept
		{
			return m_passes.size();
		}

		[[nodiscard]] const std::vector<std::string_view>& LastFiredPasses() const noexcept
		{
			return m_lastFiredPasses;
		}

	private:
		[[nodiscard]] bool RunFixpoint(ir::Function& function, std::vector<std::string_view>* fired) const;

		std::vector<PassEntry> m_passes;
		mutable std::vector<std::string_view> m_lastFiredPasses;
	};

	struct ConstantFolding
	{
		[[nodiscard]] static constexpr std::string_view Name() noexcept
		{
			return "constant-folding";
		}
		[[nodiscard]] static bool Run(ir::Function& function);
	};
	struct DeadCodeElim
	{
		[[nodiscard]] static constexpr std::string_view Name() noexcept
		{
			return "dead-code-elim";
		}
		[[nodiscard]] static bool Run(ir::Function& function);
	};
	struct UnreachableBlockElim
	{
		[[nodiscard]] static constexpr std::string_view Name() noexcept
		{
			return "unreachable-block-elim";
		}
		[[nodiscard]] static bool Run(ir::Function& function);
	};
	struct JumpSimplification
	{
		[[nodiscard]] static constexpr std::string_view Name() noexcept
		{
			return "jump-simplification";
		}
		[[nodiscard]] static bool Run(ir::Function& function);
	};

	[[nodiscard]] Optimizer MakeOptimizer(OptimizationLevel level);

	struct OptimizeReport
	{
		bool changed{};
		std::size_t passCount{};
		std::vector<std::string_view> firedPasses;
	};

	// Runs the passes of the level over the module in place.
	[[nodiscard]] OptimizeReport Optimize(ir::Module& module, OptimizationLevel level);

} // namespace asmstudio
