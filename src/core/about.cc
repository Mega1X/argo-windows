#include "core/about.h"

#include <string_view>

namespace argo::core {

std::string EngineLabel(const std::string& chromium, const std::string& cef) {
  return cef.empty() ? "Chromium " + chromium : "Chromium " + chromium + " \xC2\xB7 CEF " + cef;
}

std::string VersionLine(const std::string& version, const std::string& build, const std::string& engine,
                        const std::string& product) {
  std::string line = product + " " + version;
  if (!build.empty()) line += " (" + build + ")";
  if (!engine.empty()) line += " \xC2\xB7 " + engine;
  return line;
}

std::string WindowsLabel(unsigned major, unsigned minor, unsigned build) {
  const std::string number = std::to_string(major) + "." + std::to_string(minor) + "." + std::to_string(build);
  if (major == 10 && minor == 0) return std::string(build >= 22000 ? "Windows 11" : "Windows 10") + " (" + number + ")";
  return "Windows " + number;
}

std::string BrowserInfo(const std::string& version_line, const std::string& system) {
  return version_line + "\n" + system;
}

std::string BrowserInfoNotice(const std::string& product) { return "Copied " + product + " info"; }

std::string AboutVersion(const std::string& version, const std::string& build) {
  return "Version " + version + (build.empty() ? "" : " (" + build + ")");
}

std::string AboutUpdates(const std::string& ready, const std::string& said) {
  if (!ready.empty()) return "Argo " + ready + " is ready. It installs when you quit";
  return said.empty() ? "Argo checks for updates once a day" : said;
}

std::string FeedNotice(int status, const std::string& notice) {
  return status == 404 ? "The newest version isn\xE2\x80\x99t ready to download yet" : notice;
}

std::string ReleasesPage(const std::string& feed) {
  constexpr std::string_view kSite = "https://github.com/";
  const size_t end = feed.find("/releases/latest/");
  if (feed.rfind(kSite, 0) != 0 || end == std::string::npos) return std::string();
  return feed.substr(0, end) + "/releases";
}

}  // namespace argo::core
