#pragma once

#include <asmstudio/text/AsmProgram.h>
#include <asmstudio/text/Parser.h>

#include <algorithm>
#include <cstddef>
#include <string_view>

namespace asmstudio
{
// in c++20 and later, we can use a fixed-size string literal wrapper to allow passing string literals as non-type
// template parameters to asm_parse<Src>() for compile-time parsing and validation of embedded assembly code.
template <std::size_t N>
struct FixedString
{
    char data[N]{};

    constexpr FixedString(const char (&s)[N]) noexcept
    {
        std::copy(s, s + N, data);
    }

    [[nodiscard]] constexpr std::string_view view() const noexcept
    {
        return { data, N - 1 };
    }
};

// ---------------------------------------------------------------------------
// asm_parse<Src>() — consteval: validates embedded assembly at compile time.
//
// Usage:
//   constexpr auto prog = asm_parse<R"(
//       mov r0, 0
//       add r0, 1
//       ret
//   )">();
//   static_assert(prog.ok());
//   static_assert(prog.instructionCount() == 3);
template <FixedString Src>
[[nodiscard]] consteval text::ParsedProgram asm_parse() noexcept
{
    return text::parse(Src.view());
}

[[nodiscard]] inline text::ParsedProgram asm_parse_runtime(std::string_view src)
{
    return text::parse(src);
}
} // namespace asmstudio
