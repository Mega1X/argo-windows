#include "core/find.h"

namespace argo::core {

std::string FindCountText(const std::string& query, std::optional<int> matches, int active) {
  if (query.empty() || !matches) return std::string();
  const int count = *matches < 0 ? 0 : *matches;
  const int shown = count == 0 ? 0 : (active < 0 ? 0 : (active > count ? count : active));
  return std::to_string(shown) + "/" + std::to_string(count);
}

}  // namespace argo::core
