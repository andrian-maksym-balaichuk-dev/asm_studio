#pragma once

#include <array>
#include <cstddef>
#include <string_view>

namespace asmstudio::text
{
	inline constexpr std::size_t MaxInstructions = 256;
	inline constexpr std::size_t MaxLabels = 64;
	inline constexpr std::size_t MaxDiagnostics = 16;

	struct ParsedInstruction
	{
		std::string_view mnemonic;
		std::string_view firstOperand;
		std::string_view secondOperand;
		std::uint32_t line{};
	};

	struct ParsedLabel
	{
		std::string_view name;
		std::uint32_t instructionIndex{}; // index of first instruction after the label
		std::uint32_t line{};
	};

	struct ParseDiagnostic
	{
		std::string_view message;
		std::uint32_t line{};
		std::uint32_t col{};
		bool isError{ false };
	};

	struct ParsedProgram
	{
		std::array<ParsedInstruction, MaxInstructions> instructions{};
		std::array<ParsedLabel, MaxLabels> labels{};
		std::array<ParseDiagnostic, MaxDiagnostics> diagnostics{};
		std::size_t instructionCountValue{};
		std::size_t labelCountValue{};
		std::size_t diagnosticCountValue{};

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

		[[nodiscard]] constexpr std::size_t InstructionCount() const noexcept
		{
			return instructionCountValue;
		}
		[[nodiscard]] constexpr std::size_t LabelCount() const noexcept
		{
			return labelCountValue;
		}
		[[nodiscard]] constexpr std::size_t DiagCount() const noexcept
		{
			return diagnosticCountValue;
		}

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

		constexpr void AddDiagnostic(std::string_view message, std::uint32_t line, const std::uint32_t col, const bool isError)
		{
			if (diagnosticCountValue < MaxDiagnostics)
			{
				diagnostics[diagnosticCountValue++] = { .message = message, .line = line, .col = col, .isError = isError };
			}
		}
	};
} // namespace asmstudio::text
