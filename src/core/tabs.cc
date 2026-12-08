#include "core/tabs.h"

#include <algorithm>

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

std::optional<size_t> NumberedTab(int number, size_t count) {
  if (number < 1 || number > 9 || count == 0) return std::nullopt;
  if (number == 9) return count - 1;
  if (static_cast<size_t>(number) > count) return std::nullopt;
  return static_cast<size_t>(number - 1);
}

std::optional<size_t> NumberedSpace(int number, size_t count) {
  if (number < 1 || number > 9 || static_cast<size_t>(number) > count) return std::nullopt;
  return static_cast<size_t>(number - 1);
}

std::optional<size_t> SteppedSpace(int step, size_t index, size_t count) {
  if (count < 2 || index >= count || step == 0) return std::nullopt;
  const long long n = static_cast<long long>(count);
  return static_cast<size_t>(((static_cast<long long>(index) + step) % n + n) % n);
}

std::optional<std::string> FreeSpace(const std::vector<std::string>& spaces, const std::vector<std::string>& shown) {
  for (const std::string& space : spaces) {
    if (std::find(shown.begin(), shown.end(), space) == shown.end()) return space;
  }
  return std::nullopt;
}

WindowSpot CascadedSpot(WindowSpot from, int width, int height, WindowSpot area_origin, int area_width,
                        int area_height, int step) {
  WindowSpot spot{from.x + step, from.y + step};
  if (spot.x + width > area_origin.x + area_width) spot.x = area_origin.x;
  if (spot.y + height > area_origin.y + area_height) spot.y = area_origin.y;
  return spot;
}

bool FrameShows(WindowSpot at, int width, int height, WindowSpot area_origin, int area_width, int area_height) {
  if (width <= 0 || height <= 0) return false;
  const int left = std::max(at.x, area_origin.x);
  const int right = std::min(at.x + width, area_origin.x + area_width);
  const int top = std::max(at.y, area_origin.y);
  const int bottom = std::min(at.y + std::min(height, 40), area_origin.y + area_height);
  return right - left >= 100 && bottom - top >= 24;
}

}  // namespace argo::core
