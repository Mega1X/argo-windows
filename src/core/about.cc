#include "core/about.h"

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

}  // namespace argo::core
