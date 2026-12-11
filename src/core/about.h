// What Argo says about itself: its version on one line, as a bug report asks for
// it, and Copy Browser Info's lines (the Mac's Help menu).
#pragma once

#include <string>

namespace argo::core {

// The engine as the Mac names it (EngineVersion.label): "Chromium 156.0.8078.129",
// then " · CEF <version>" for a build on CEF.
std::string EngineLabel(const std::string& chromium, const std::string& cef);

// Argo's version on one line (the Mac's ArgoVersion.line): "Argo 0.2.1 (512) ·
// Chromium …"; an empty build leaves its brackets out, an empty engine its part.
std::string VersionLine(const std::string& version, const std::string& build, const std::string& engine,
                        const std::string& product = "Argo");

// Windows as Copy Browser Info names it: "Windows 11 (10.0.26100)". Windows 11
// still reports 10.0, with builds from 22000.
std::string WindowsLabel(unsigned major, unsigned minor, unsigned build);

// Copy Browser Info (the Mac's copyAppInfo): the version line, then the system.
std::string BrowserInfo(const std::string& version_line, const std::string& system);

// Its notice, as the Mac's: "Copied Argo info".
std::string BrowserInfoNotice(const std::string& product = "Argo");

}  // namespace argo::core
