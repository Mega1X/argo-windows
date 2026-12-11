#include "core/find.h"

namespace argo::core {

std::string FindCountText(const std::string& query, std::optional<int> matches, int active) {
  if (query.empty() || !matches) return std::string();
  const int count = *matches < 0 ? 0 : *matches;
  const int shown = count == 0 ? 0 : (active < 0 ? 0 : (active > count ? count : active));
  return std::to_string(shown) + "/" + std::to_string(count);
}

std::string SelectionToFind(const std::string& selected) {
  auto space = [](char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v'; };
  size_t start = 0, end = selected.size();
  while (start < end && space(selected[start])) ++start;
  while (end > start && space(selected[end - 1])) --end;
  return selected.substr(start, end - start);
}

}  // namespace argo::core
