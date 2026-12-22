#pragma once

#include <asmstudio/ir/Module.h>

#include <concepts>
#include <string_view>

namespace asmstudio
{
template <typename P>
concept Pass = requires(P pass, ir::Function& function) {
    { pass.run(function) } -> std::same_as<bool>;
    { pass.name() } -> std::convertible_to<std::string_view>;
};

} // namespace asmstudio
