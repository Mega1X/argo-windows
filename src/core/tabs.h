// Decisions about tabs that need no window: what a tab's button says and
// which tab is shown after the shown one closes.
#pragma once

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace argo::core {

// Longest tab label, in characters, before it ends in an ellipsis.
inline constexpr size_t kTabLabelMax = 24;

// The page's title, else its host, else "New tab", shortened to kTabLabelMax.
std::string TabLabel(std::string_view title, std::string_view url);

// The tab shown after `closing` closes, as on the Mac (ArgoCore's CloseSuccessor):
// the tab shown just before it if that one is still open, else its neighbour on the
// left, else on the right. Nothing when it was the last tab.
template <typename Id>
std::optional<Id> CloseSuccessor(const Id& closing, const std::optional<Id>& previous,
                                 const std::vector<Id>& tabs) {
  const auto it = std::find(tabs.begin(), tabs.end(), closing);
  if (previous && *previous != closing &&
      std::find(tabs.begin(), tabs.end(), *previous) != tabs.end()) {
    return previous;
  }
  if (it == tabs.end()) return std::nullopt;
  if (it != tabs.begin()) return *(it - 1);
  if (it + 1 != tabs.end()) return *(it + 1);
  return std::nullopt;
}

}  // namespace argo::core
