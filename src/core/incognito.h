// New Incognito Window without ArgoCore: which commands such a window runs, and
// its name and colours, as ArgoCore's IncognitoWindow decides them.
#pragma once

#include <string_view>

namespace argo::core {

// False for what edits or switches spaces, keeps a tab in the sidebar, brings back
// a closed tab or imports into a new space.
bool IncognitoAllowsFor(std::string_view command);

// Dark, as the Mac's incognito theme (#141318 to #2B2638): light text over a near-black
// sidebar, as ArgoCore's IncognitoWindow.look builds it.
inline constexpr char kIncognitoTitle[] = "Incognito";
inline constexpr char kIncognitoSidebar[] = "#1B1922";
inline constexpr char kIncognitoShown[] = "#3C3748";
inline constexpr char kIncognitoInk[] = "#F2F2F3";
inline constexpr char kIncognitoSecondary[] = "#A8A7AB";
inline constexpr char kIncognitoDivider[] = "#36343C";

}  // namespace argo::core
