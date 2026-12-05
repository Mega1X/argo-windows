#include "core/tabs.h"

#include "core/address.h"
#include "core/start_page.h"

namespace argo::core {
namespace {

// Byte length of the first `max_chars` UTF-8 characters of `s`.
size_t Utf8Prefix(std::string_view s, size_t max_chars, bool* cut) {
  size_t chars = 0;
  for (size_t i = 0; i < s.size(); ++i) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    if ((c & 0xC0) != 0x80) {  // a lead byte starts a character
      if (chars == max_chars) {
        *cut = true;
        return i;
      }
      ++chars;
    }
  }
  *cut = false;
  return s.size();
}

}  // namespace

std::string TabLabel(std::string_view title, std::string_view url) {
  std::string label = Trim(title);
  if (label.empty() || label == url || IsStartPage(label)) {
    label = HostOf(url);
    if (label.rfind("www.", 0) == 0) label.erase(0, 4);
  }
  if (label.empty()) return "New tab";
  bool cut = false;
  const size_t n = Utf8Prefix(label, kTabLabelMax - 1, &cut);
  if (!cut || Utf8Prefix(label, kTabLabelMax, &cut) == label.size()) return label;
  return label.substr(0, n) + "\xE2\x80\xA6";  // …
}

}  // namespace argo::core
