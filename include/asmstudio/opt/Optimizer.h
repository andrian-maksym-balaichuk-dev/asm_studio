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
	/**
	 * @brief A registered pass with its type erased.
	 */
	struct PassEntry
	{
		std::string name;
		std::function<bool(ir::Function&)> run;
	};

	/**
	 * @brief Runs passes over IR until none of them changes anything.
	 */
	class Optimizer
	{
	public:
		/**
		 * @brief Appends a pass; passes run in the order they were added.
		 *
		 * @tparam P Type that satisfies Pass.
		 * @param pass Pass object, stored by value.
		 */
		template <Pass P>
		void AddPass(P pass)
		{
			m_passes.push_back({ std::string{ pass.Name() }, [passImpl = std::move(pass)](ir::Function& function) mutable {
				                    return passImpl.Run(function);
			                    } });
		}

		/**
		 * @brief Optimizes one function in place. LastFiredPasses() is not updated.
		 *
		 * @param function Function to change.
		 * @return True if anything changed.
		 */
		[[nodiscard]] bool Run(ir::Function& function) const;
		/**
		 * @brief Optimizes every function in place.
		 *
		 * @param module Module to change.
		 * @return True if anything changed.
		 */
		[[nodiscard]] bool Run(ir::Module& module) const;

		/**
		 * @brief Optimizes every function in place and reports each change as it happens.
		 *
		 * @param module Module to change.
		 * @param changedBy Called with the pass name each time a pass changes a function.
		 * @return True if anything changed.
		 */
		[[nodiscard]] bool Run(ir::Module& module, const std::function<void(std::string_view)>& changedBy) const;

		/**
		 * @brief Replaces all passes with the set of a level.
		 *
		 * @param level Level to apply.
		 */
		void SetLevel(OptimizationLevel level);

		/**
		 * @brief Counts the registered passes.
		 *
		 * @return The count.
		 */
		[[nodiscard]] std::size_t PassCount() const noexcept
		{
			return m_passes.size();
		}

		/**
		 * @brief Names the passes that changed something in the last module run.
		 *
		 * @return Views into this optimizer; they end with it or with SetLevel().
		 */
		[[nodiscard]] const std::vector<std::string_view>& LastFiredPasses() const noexcept
		{
			return m_lastFiredPasses;
		}

	private:
		/**
		 * @brief Repeats all passes until a full round changes nothing.
		 *
		 * @param function Function to change.
		 * @param fired Receives the names of passes that changed something, or nullptr.
		 * @param changedBy Called after each change, if set.
		 * @return True if anything changed.
		 */
		[[nodiscard]] bool
		RunFixpoint(ir::Function& function, std::vector<std::string_view>* fired, const std::function<void(std::string_view)>& changedBy = {}) const;

		std::vector<PassEntry> m_passes;
		mutable std::vector<std::string_view> m_lastFiredPasses;
	};

	/**
	 * @brief Replaces operations on constants with their result.
	 */
	struct ConstantFolding
	{
		/**
		 * @brief Gives the pass name.
		 *
		 * @return "constant-folding".
		 */
		[[nodiscard]] static constexpr std::string_view Name() noexcept
		{
			return "constant-folding";
		}
		/**
		 * @brief Applies the pass in place.
		 *
		 * @param function Function to change.
		 * @return True if anything changed.
		 */
		[[nodiscard]] static bool Run(ir::Function& function);
	};
	/**
	 * @brief Reads the source of a copy instead of the copy, and writes results where they are copied to.
	 */
	struct CopyPropagation
	{
		/**
		 * @brief Gives the pass name.
		 *
		 * @return "copy-propagation".
		 */
		[[nodiscard]] static constexpr std::string_view Name() noexcept
		{
			return "copy-propagation";
		}
		/**
		 * @brief Applies the pass in place.
		 *
		 * @param function Function to change.
		 * @return True if anything changed.
		 */
		[[nodiscard]] static bool Run(ir::Function& function);
	};
	/**
	 * @brief Removes instructions whose result nothing can read afterwards. Instructions that can fail stay.
	 */
	struct DeadCodeElim
	{
		/**
		 * @brief Gives the pass name.
		 *
		 * @return "dead-code-elim".
		 */
		[[nodiscard]] static constexpr std::string_view Name() noexcept
		{
			return "dead-code-elim";
		}
		/**
		 * @brief Applies the pass in place.
		 *
		 * @param function Function to change.
		 * @return True if anything changed.
		 */
		[[nodiscard]] static bool Run(ir::Function& function);
	};
	/**
	 * @brief Removes blocks the entry cannot reach.
	 */
	struct UnreachableBlockElim
	{
		/**
		 * @brief Gives the pass name.
		 *
		 * @return "unreachable-block-elim".
		 */
		[[nodiscard]] static constexpr std::string_view Name() noexcept
		{
			return "unreachable-block-elim";
		}
		/**
		 * @brief Applies the pass in place.
		 *
		 * @param function Function to change.
		 * @return True if anything changed.
		 */
		[[nodiscard]] static bool Run(ir::Function& function);
	};
	/**
	 * @brief Turns a branch on a constant into a jump.
	 */
	struct JumpSimplification
	{
		/**
		 * @brief Gives the pass name.
		 *
		 * @return "jump-simplification".
		 */
		[[nodiscard]] static constexpr std::string_view Name() noexcept
		{
			return "jump-simplification";
		}
		/**
		 * @brief Applies the pass in place.
		 *
		 * @param function Function to change.
		 * @return True if anything changed.
		 */
		[[nodiscard]] static bool Run(ir::Function& function);
	};

	/**
	 * @brief Creates an optimizer with the passes of a level.
	 *
	 * @param level Level to apply.
	 * @return The optimizer.
	 */
	[[nodiscard]] Optimizer MakeOptimizer(OptimizationLevel level);

	/**
	 * @brief What one optimization did.
	 */
	struct OptimizeReport
	{
		bool changed{};
		std::size_t passCount{};
		std::vector<std::string> firedPasses;
	};

	/**
	 * @brief Runs the passes of a level over a module in place.
	 *
	 * @param module Module to change.
	 * @param level Level to apply.
	 * @return The report.
	 */
	[[nodiscard]] OptimizeReport Optimize(ir::Module& module, OptimizationLevel level);

} // namespace asmstudio
