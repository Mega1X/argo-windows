// The space editor's icon box, which holds one emoji: what it keeps while someone types in it.
#pragma once

#include <string>
#include <string_view>

namespace argo::core {

// What the box shows once its text went from `before` to `now`. An emoji typed or pasted beside the one there
// takes its place, since a space has one icon and Save would keep the old one. The parts of one emoji that arrive
// one by one (a skin tone, a joined family, a flag's second letter) stay together.
std::string IconTyped(std::string_view before, std::string_view now);

}  // namespace argo::core
