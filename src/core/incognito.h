// New Incognito Window without ArgoCore: which commands such a window runs, and
// its name and colours, as ArgoCore's IncognitoWindow decides them.
#pragma once

#include <string_view>

namespace argo::core {

// False for what edits or switches spaces, keeps a tab in the sidebar, brings back
// a closed tab or imports into a new space.
bool IncognitoAllowsFor(std::string_view command);

// The Mac's incognito theme in the light tint every space gets on Windows.
inline constexpr char kIncognitoTitle[] = "Incognito";
inline constexpr char kIncognitoSidebar[] = "#EEEEF1";
inline constexpr char kIncognitoShown[] = "#F7F6F8";

}  // namespace argo::core
