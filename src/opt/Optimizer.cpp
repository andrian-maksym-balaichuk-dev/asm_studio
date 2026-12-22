#include <asmstudio/opt/Optimizer.h>

#include <algorithm>

namespace asmstudio
{
	[[nodiscard]] bool
	Optimizer::RunFixpoint(ir::Function& function, std::vector<std::string_view>* fired, const std::function<void(std::string_view)>& changedBy) const
	{
		bool anyChanged{ false };
		bool changed{ true };

		while (changed)
		{
			changed = false;
			for (const auto& pass : m_passes)
			{
				if (pass.run(function))
				{
					changed = true;
					anyChanged = true;
					if (changedBy)
					{
						changedBy(pass.name);
					}
					if (fired != nullptr)
					{
						const std::string_view name{ pass.name };
						if (std::ranges::find(*fired, name) == fired->end())
						{
							fired->push_back(name);
						}
					}
				}
			}
		}
		return anyChanged;
	}

	[[nodiscard]] bool Optimizer::Run(ir::Function& function) const
	{
		return RunFixpoint(function, nullptr);
	}

	[[nodiscard]] bool Optimizer::Run(ir::Module& module) const
	{
		m_lastFiredPasses.clear();
		bool changed{ false };
		for (auto& function : module.functions)
		{
			if (RunFixpoint(function, &m_lastFiredPasses))
			{
				changed = true;
			}
		}
		return changed;
	}

	[[nodiscard]] bool Optimizer::Run(ir::Module& module, const std::function<void(std::string_view)>& changedBy) const
	{
		m_lastFiredPasses.clear();
		bool changed{ false };
		for (auto& function : module.functions)
		{
			changed = RunFixpoint(function, &m_lastFiredPasses, changedBy) || changed;
		}
		return changed;
	}

	void Optimizer::SetLevel(const OptimizationLevel level)
	{
		m_passes.clear();

		switch (level)
		{
		case OptimizationLevel::None: break;
		case OptimizationLevel::Basic:
			AddPass(ConstantFolding{});
			AddPass(CopyPropagation{});
			AddPass(DeadCodeElim{});
			break;
		case OptimizationLevel::Aggressive:
		case OptimizationLevel::Experimental:
			AddPass(ConstantFolding{});
			AddPass(CopyPropagation{});
			AddPass(DeadCodeElim{});
			AddPass(JumpSimplification{});
			AddPass(UnreachableBlockElim{});
			break;
		}
	}

	[[nodiscard]] Optimizer MakeOptimizer(const OptimizationLevel level)
	{
		Optimizer optimizer{};
		optimizer.SetLevel(level);
		return optimizer;
	}

	OptimizeReport Optimize(ir::Module& module, const OptimizationLevel level)
	{
		const Optimizer optimizer{ MakeOptimizer(level) };
		const bool changed{ optimizer.Run(module) };
		const auto& fired{ optimizer.LastFiredPasses() };
		// Copied: the views point into the local optimizer.
		return { .changed = changed, .passCount = optimizer.PassCount(), .firedPasses = { fired.begin(), fired.end() } };
	}
} // namespace asmstudio
