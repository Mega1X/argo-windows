// Find in page: what the find bar says, as the Mac's does (FindBarView).
#pragma once

#include <optional>
#include <string>

namespace argo::core {

// The find bar's size and how far it sits in from the page's top right
// corner, as the Mac's (ArgoMetrics.findBarSize, findBarInset).
inline constexpr int kFindBarWidth = 300;
inline constexpr int kFindBarHeight = 38;
inline constexpr int kFindBarInset = 10;

// The count beside the field: "2/7" (the shown match, of how many), "0/0" when
// nothing matches, and nothing while there is no text or the page hasn't
// answered yet (`matches` empty).
std::string FindCountText(const std::string& query, std::optional<int> matches, int active);

}  // namespace argo::core
