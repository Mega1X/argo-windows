// A video ad's Skip button takes only a real press: where the page's script (ArgoCore's VideoAdSkipper) asks for one.
#pragma once

#include <optional>
#include <string_view>
#include <utility>

namespace argo::core {

// "1040,543": the button's middle, in the page's own pixels. Nothing for anything else, or a spot no window has.
std::optional<std::pair<int, int>> SkipSpot(std::string_view text);

}  // namespace argo::core
