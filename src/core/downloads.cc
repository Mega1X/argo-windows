#include "core/downloads.h"

#include <cmath>
#include <cstdio>

#include "core/profile.h"

namespace argo::core {

std::string DownloadFileName(const std::string& suggested) {
  std::string name;
  for (const char c : suggested) {
    // The Mac replaces / and :; Windows refuses \ * ? " < > | and control characters in a name too.
    const bool refused = c == '/' || c == ':' || c == '\\' || c == '*' || c == '?' || c == '"' || c == '<' ||
                         c == '>' || c == '|' || (static_cast<unsigned char>(c) < 0x20);
    name += refused ? '-' : c;
  }
  while (!name.empty() && name.front() == '.') name.erase(name.begin());
  // Windows drops trailing dots and spaces from a name.
  while (!name.empty() && (name.back() == '.' || name.back() == ' ')) name.pop_back();
  if (name.find_first_not_of(' ') == std::string::npos) return "download";
  return name;
}

std::filesystem::path DownloadPath(const std::filesystem::path& folder, const std::string& suggested,
                                   const std::function<bool(const std::filesystem::path&)>& exists) {
  const std::string name = DownloadFileName(suggested);
  const size_t dot = name.rfind('.');
  const std::string base = dot == std::string::npos || dot == 0 ? name : name.substr(0, dot);
  const std::string ext = dot == std::string::npos || dot == 0 ? std::string() : name.substr(dot);
  std::filesystem::path dest = folder / PathFromUtf8(name);
  for (int n = 1; exists(dest) && n < 10000; ++n) {
    dest = folder / PathFromUtf8(base + " (" + std::to_string(n) + ")" + ext);
  }
  return dest;
}

std::string DownloadBytes(long long bytes) {
  if (bytes < 1000) return std::to_string(bytes < 0 ? 0 : bytes) + " bytes";
  const char* units[] = {"KB", "MB", "GB", "TB"};
  double v = static_cast<double>(bytes) / 1000;
  int i = 0;
  while (v >= 999.95 && i < 3) {
    v /= 1000;
    ++i;
  }
  if (i == 0) return std::to_string(static_cast<long long>(std::llround(v))) + " KB";
  const double r = std::round(v * 10) / 10;
  char text[32];
  if (r == std::round(r)) {
    std::snprintf(text, sizeof(text), "%lld %s", static_cast<long long>(r), units[i]);
  } else {
    std::snprintf(text, sizeof(text), "%.1f %s", r, units[i]);
  }
  return text;
}

}  // namespace argo::core
