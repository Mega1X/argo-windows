#include "core/little.h"

#include <algorithm>
#include <cctype>

namespace argo::core {
namespace {

std::string Lower(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return out;
}

// The scheme, lower case, and what follows "scheme:".
std::string SchemeOf(std::string_view url, std::string_view* rest) {
  const size_t colon = url.find(':');
  if (colon == std::string_view::npos || colon == 0) return {};
  for (size_t i = 0; i < colon; ++i) {
    const char c = url[i];
    if (!std::isalnum(static_cast<unsigned char>(c)) && c != '+' && c != '-' && c != '.') return {};
  }
  if (rest) *rest = url.substr(colon + 1);
  return Lower(url.substr(0, colon));
}

}  // namespace

std::string LittleHost(std::string_view url) {
  std::string_view rest;
  const std::string scheme = SchemeOf(url, &rest);
  if ((scheme != "http" && scheme != "https") || rest.substr(0, 2) != "//") return {};
  rest = rest.substr(2);
  rest = rest.substr(0, rest.find_first_of("/?#"));
  if (const size_t at = rest.rfind('@'); at != std::string_view::npos) rest = rest.substr(at + 1);
  std::string host;
  if (!rest.empty() && rest.front() == '[') {
    const size_t close = rest.find(']');
    if (close == std::string_view::npos) return {};
    return Lower(rest.substr(0, close + 1));
  }
  host = Lower(rest.substr(0, rest.find(':')));
  if (host.rfind("www.", 0) == 0) host.erase(0, 4);
  return host;
}

bool LittleInsecure(std::string_view url) {
  std::string_view rest;
  if (SchemeOf(url, &rest) != "http" || rest.substr(0, 2) != "//") return false;
  rest = rest.substr(2);
  rest = rest.substr(0, rest.find_first_of("/?#"));
  return !rest.empty();
}

bool LoadsInLittleWindow(std::string_view url, bool shift_click, bool new_tab) {
  if (shift_click) return true;
  if (!new_tab) return false;
  const std::string scheme = SchemeOf(url, nullptr);
  return scheme == "http" || scheme == "https" || scheme == "file";
}

std::string OpenInLabel(const std::string& space_name) {
  return "Open in " + (space_name.empty() ? std::string("Space") : space_name);
}

std::vector<OpenInRow> OpenInMenu(const std::vector<OpenInSpaceName>& spaces, const std::string& named) {
  std::vector<OpenInRow> rows;
  for (const OpenInSpaceName& space : spaces) {
    const std::string title = space.title.empty() ? std::string("Space") : space.title;
    rows.push_back({space.id, space.emoji.empty() ? title : space.emoji + " " + title, space.id == named});
  }
  return rows;
}

LittleFrame LittleFrameIn(int area_x, int area_y, int area_width, int area_height, int width, int height) {
  LittleFrame frame;
  frame.width = (std::max)(kLittleMinWidth, (std::min)(width, area_width));
  frame.height = (std::max)(kLittleMinHeight, (std::min)(height, area_height));
  frame.x = area_x + (std::max)(0, (area_width - frame.width) / 2);
  frame.y = area_y + (std::max)(0, (area_height - frame.height) / 2);
  return frame;
}

}  // namespace argo::core
