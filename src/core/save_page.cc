#include "core/save_page.h"

#include <algorithm>
#include <cctype>

namespace argo::core {

std::string SavePageNameFor(std::string_view title) {
  std::string base;
  for (const char c : title) {
    const bool forbidden = std::string_view("/:\\*?\"<>|").find(c) != std::string_view::npos ||
                           static_cast<unsigned char>(c) < 32;
    base += forbidden ? '-' : c;
  }
  while (!base.empty() && (base.back() == '.' || base.back() == ' ')) base.pop_back();
  while (!base.empty() && base.front() == ' ') base.erase(base.begin());
  // At most 120 characters, not cutting one of UTF-8's in two.
  size_t count = 0, cut = base.size();
  for (size_t i = 0; i < base.size(); ++i) {
    if ((static_cast<unsigned char>(base[i]) & 0xC0) != 0x80 && count++ == 120) {
      cut = i;
      break;
    }
  }
  base.resize(cut);
  while (!base.empty() && base.back() == ' ') base.pop_back();
  return (base.empty() ? std::string("Page") : base) + ".mhtml";
}

bool SavePageSingleFileFor(std::string_view path) {
  std::string lower(path);
  std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return std::tolower(c); });
  return !(lower.ends_with(".html") || lower.ends_with(".htm"));
}

}  // namespace argo::core
