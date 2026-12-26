#include "core/space_icon.h"

#include <cstdint>

#include "core/address.h"

namespace argo::core {
namespace {

constexpr std::string_view kJoiner = "\xE2\x80\x8D";  // U+200D

// The first character of `s` as its code point, 0 for none.
uint32_t FirstPoint(std::string_view s) {
  if (s.empty()) return 0;
  const auto lead = static_cast<unsigned char>(s[0]);
  const size_t length = lead < 0x80 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4;
  if (s.size() < length) return 0;
  uint32_t point = length == 1 ? lead : lead & (0xFFu >> (length + 1));
  for (size_t i = 1; i < length; ++i) point = (point << 6) | (static_cast<unsigned char>(s[i]) & 0x3Fu);
  return point;
}

bool IsFlagLetter(uint32_t point) { return point >= 0x1F1E6 && point <= 0x1F1FF; }

// Whether `more` goes on with the emoji `before` ends in rather than starting another.
bool Continues(std::string_view before, std::string_view more) {
  if (before.ends_with(kJoiner)) return true;
  const uint32_t point = FirstPoint(more);
  // A flag is two letters: the second belongs to a first on its own.
  if (IsFlagLetter(point)) return before.size() == 4 && IsFlagLetter(FirstPoint(before));
  return point == 0x200D || point == 0x20E3 || point == 0xFE0E || point == 0xFE0F ||  // joiner, keycap, text or emoji look
         point == 0xFFFD ||                                                          // half a character so far
         (point >= 0x1F3FB && point <= 0x1F3FF) || (point >= 0xE0020 && point <= 0xE007F);  // skin tones, flag tags
}

}  // namespace

std::string IconTyped(std::string_view before, std::string_view now) {
  if (before.empty() || now.size() <= before.size()) return std::string(now);
  if (now.starts_with(before)) {
    const std::string_view more = now.substr(before.size());
    if (Continues(before, more)) return std::string(now);
    const std::string kept = Trim(more);
    return kept.empty() ? std::string(before) : kept;
  }
  if (now.ends_with(before)) {
    const std::string kept = Trim(now.substr(0, now.size() - before.size()));
    return kept.empty() ? std::string(before) : kept;
  }
  return std::string(now);
}

}  // namespace argo::core
