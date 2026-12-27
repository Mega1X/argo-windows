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

AfterPage AfterPageGone(bool pages_left, bool window_closing) {
  if (pages_left) return AfterPage::kNothing;
  return window_closing ? AfterPage::kCloseWindow : AfterPage::kNewTab;
}

bool CloseKeepsTab(bool start_page, bool others_open) { return start_page && !others_open; }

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

WindowSpot CenteredSpot(int width, int height, WindowSpot area_origin, int area_width, int area_height) {
  return {area_origin.x + std::max(0, (area_width - width) / 2), area_origin.y + std::max(0, (area_height - height) / 2)};
}

bool FrameShows(WindowSpot at, int width, int height, WindowSpot area_origin, int area_width, int area_height) {
  if (width <= 0 || height <= 0) return false;
  const int left = std::max(at.x, area_origin.x);
  const int right = std::min(at.x + width, area_origin.x + area_width);
  const int top = std::max(at.y, area_origin.y);
  const int bottom = std::min(at.y + std::min(height, 40), area_origin.y + area_height);
  return right - left >= 100 && bottom - top >= 24;
}

std::optional<size_t> RecentTabFor(const std::vector<RecentTab>& tabs, size_t current, int step) {
  if (current >= tabs.size()) return std::nullopt;
  // One card per tab or split, in sidebar order: its newest age, and the pane it opens.
  struct Card {
    int split = 0;
    double age = -1;
    size_t opens = 0;
    bool holds_current = false;
    size_t order = 0;
  };
  std::vector<Card> cards;
  for (size_t i = 0; i < tabs.size(); ++i) {
    const RecentTab& tab = tabs[i];
    const bool selected = i == current;
    if (!selected && tab.pinned && !tab.loaded) continue;
    const double age = selected ? 0 : tab.age;
    Card* card = nullptr;
    if (tab.split) {
      for (Card& c : cards) {
        if (c.split == tab.split) card = &c;
      }
    }
    if (!card) {
      cards.push_back(Card{tab.split, -1, i, false, cards.size()});
      card = &cards.back();
    }
    if (age >= 0 && (card->age < 0 || age < card->age)) {
      card->age = age;
      if (!card->holds_current) card->opens = i;
    }
    if (selected) {
      card->holds_current = true;
      card->opens = i;
    }
  }
  std::erase_if(cards, [](const Card& c) { return c.age < 0; });
  std::stable_sort(cards.begin(), cards.end(), [](const Card& a, const Card& b) {
    if (a.holds_current != b.holds_current) return a.holds_current;
    if (a.age != b.age) return a.age < b.age;
    return a.order < b.order;
  });
  if (cards.size() < 2) return std::nullopt;
  return step < 0 ? cards.back().opens : cards[1].opens;
}

DuplicatePlace DuplicatePlaceFor(std::string_view section, bool in_split) {
  if (section == "favorite") return DuplicatePlace::kTodayEnd;
  return in_split ? DuplicatePlace::kAfterSplit : DuplicatePlace::kAfter;
}

std::vector<double> SplitPaneLengths(const std::vector<double>& widths, size_t panes, double length,
                                     bool vertical, double gap, double minimum) {
  const size_t n = panes;
  if (n == 0) return {};
  // The stored shares, made whole (SplitPaneLayout.normalizedFactors).
  std::vector<double> factors(n, 0);
  double known_sum = 0;
  size_t known = 0;
  for (size_t i = 0; i < n; ++i) {
    if (i < widths.size() && widths[i] >= 0) {
      known_sum += widths[i];
      ++known;
    }
  }
  if (known == n && known_sum > 0) {
    for (size_t i = 0; i < n; ++i) factors[i] = widths[i] / known_sum;
  } else {
    const double remaining = (std::max)(0.0, 1 - (std::min)(known_sum, 1.0));
    for (size_t i = 0; i < n; ++i) {
      factors[i] = i < widths.size() && widths[i] >= 0 ? (std::min)(widths[i], 1.0)
                                                        : remaining / static_cast<double>(n - known);
    }
  }
  double sum = 0;
  for (double f : factors) sum += f;
  if (sum <= 0) factors.assign(n, 1.0 / static_cast<double>(n));
  else
    for (double& f : factors) f /= sum;
  // Clamped to the minimum, the larger panes giving up the room (SplitPaneLayout.compute).
  const double total = (std::max)(0.0, length - gap * static_cast<double>(n - 1));
  std::vector<double> mins(n, minimum);
  if (minimum > total / static_cast<double>(n)) {
    mins.assign(n, total / static_cast<double>(n));
  } else if (vertical) {
    for (size_t i = 0; i + 1 < n; ++i) mins[i] = (std::max)(0.0, minimum - gap);
  }
  std::vector<double> lengths(n);
  for (size_t i = 0; i < n; ++i) lengths[i] = factors[i] * total;
  for (size_t round = 0; round < n; ++round) {
    double deficit = 0;
    std::vector<size_t> flexible;
    for (size_t i = 0; i < n; ++i) {
      if (lengths[i] < mins[i]) {
        deficit += mins[i] - lengths[i];
        lengths[i] = mins[i];
      } else {
        flexible.push_back(i);
      }
    }
    if (deficit <= 0 || flexible.empty()) break;
    double flex_sum = 0;
    for (size_t i : flexible) flex_sum += lengths[i] - mins[i];
    for (size_t i : flexible) {
      const double share = flex_sum > 0 ? (lengths[i] - mins[i]) / flex_sum : 1.0 / static_cast<double>(flexible.size());
      lengths[i] -= deficit * share;
    }
  }
  return lengths;
}

std::vector<double> ExpandedSplitWidths(const std::vector<double>& widths, size_t panes, size_t pane) {
  if (pane >= panes) return widths;
  std::vector<double> expanded(panes, 0);
  expanded[pane] = 1;
  return widths == expanded ? std::vector<double>() : expanded;
}

}  // namespace argo::core
