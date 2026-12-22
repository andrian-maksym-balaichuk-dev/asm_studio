#pragma once

#include <array>
#include <cstddef>
#include <string_view>

namespace asmstudio::text
{
	/**
	 * @brief Instructions a program can hold; more is an error.
	 */
	inline constexpr std::size_t MaxInstructions = 256;
	/**
	 * @brief Labels a program can hold; more is an error.
	 */
	inline constexpr std::size_t MaxLabels = 64;
	/**
	 * @brief Diagnostics kept; later ones are dropped.
	 */
	inline constexpr std::size_t MaxDiagnostics = 16;

	/**
	 * @brief One instruction. The views point into the parsed source.
	 */
	struct ParsedInstruction
	{
		std::string_view mnemonic;
		std::string_view firstOperand;
		std::string_view secondOperand;
		std::uint32_t line{};
	};

	/**
	 * @brief A label. name points into the parsed source.
	 */
	struct ParsedLabel
	{
		std::string_view name;
		std::uint32_t instructionIndex{}; /**< index of first instruction after the label */
		std::uint32_t line{};
	};

	/**
	 * @brief A parser complaint; message has static storage.
	 */
	struct ParseDiagnostic
	{
		std::string_view message;
		std::uint32_t line{};
		std::uint32_t col{};
		bool isError{ false };
	};

	/**
	 * @brief Fixed-size parse result, usable at compile time. It must not outlive the source text.
	 */
	struct ParsedProgram
	{
		std::array<ParsedInstruction, MaxInstructions> instructions{};
		std::array<ParsedLabel, MaxLabels> labels{};
		std::array<ParseDiagnostic, MaxDiagnostics> diagnostics{};
		std::size_t instructionCountValue{};
		std::size_t labelCountValue{};
		std::size_t diagnosticCountValue{};

		/**
		 * @brief Checks for errors; warnings do not count, though text::Lower() rejects them too.
		 *
		 * @return True without errors.
		 */
		[[nodiscard]] constexpr bool Ok() const noexcept
		{
			for (std::size_t diagnosticIndex{ 0 }; diagnosticIndex < diagnosticCountValue; ++diagnosticIndex)
			{
				if (diagnostics[diagnosticIndex].isError)
				{
					return false;
				}
			}
			return true;
		}

		/**
		 * @brief Counts the parsed instructions.
		 *
		 * @return The count.
		 */
		[[nodiscard]] constexpr std::size_t InstructionCount() const noexcept
		{
			return instructionCountValue;
		}
		/**
		 * @brief Counts the parsed labels.
		 *
		 * @return The count.
		 */
		[[nodiscard]] constexpr std::size_t LabelCount() const noexcept
		{
			return labelCountValue;
		}
		/**
		 * @brief Counts the kept diagnostics.
		 *
		 * @return The count.
		 */
		[[nodiscard]] constexpr std::size_t DiagCount() const noexcept
		{
			return diagnosticCountValue;
		}

		/**
		 * @brief Stores an instruction, or an error when full.
		 *
		 * @param mnemonic Instruction word.
		 * @param firstOperand First operand, or empty.
		 * @param secondOperand Second operand, or empty.
		 * @param line Source line.
		 */
		constexpr void
		AddInstruction(std::string_view mnemonic, std::string_view firstOperand, std::string_view secondOperand, const std::uint32_t line)
		{
			if (instructionCountValue < MaxInstructions)
			{
				instructions[instructionCountValue++] = {
					.mnemonic = mnemonic, .firstOperand = firstOperand, .secondOperand = secondOperand, .line = line
				};
			}
			else
			{
				AddDiagnostic("too many instructions (limit 256)", line, 0U, true);
			}
		}

		/**
		 * @brief Stores a label, or an error when full.
		 *
		 * @param name Label without the colon.
		 * @param instructionIndex Index of the instruction after it.
		 * @param line Source line.
		 */
		constexpr void AddLabel(std::string_view name, const std::uint32_t instructionIndex, const std::uint32_t line = 0)
		{
			if (labelCountValue < MaxLabels)
			{
				labels[labelCountValue++] = { .name = name, .instructionIndex = instructionIndex, .line = line };
			}
			else
			{
				AddDiagnostic("too many labels (limit 64)", line, 0U, true);
			}
		}

		/**
		 * @brief Stores a diagnostic while there is room.
		 *
		 * @param message Text with static storage.
		 * @param line Source line.
		 * @param col Source column.
		 * @param isError False for a warning.
		 */
		constexpr void AddDiagnostic(std::string_view message, std::uint32_t line, const std::uint32_t col, const bool isError)
		{
			if (diagnosticCountValue < MaxDiagnostics)
			{
				diagnostics[diagnosticCountValue++] = { .message = message, .line = line, .col = col, .isError = isError };
			}
		}
	};
} // namespace asmstudio::text
