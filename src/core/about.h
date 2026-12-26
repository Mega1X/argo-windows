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

// The About window's version: "Version 0.2.0 (12)".
std::string AboutVersion(const std::string& version, const std::string& build);

// Its line about updates: the update that waits (`ready`, its version), else what the last check said, else that Argo
// checks by itself.
std::string AboutUpdates(const std::string& ready, const std::string& said);

// What a check that couldn't read the feed says: `notice`, but for an answer of 404, a release whose files aren't up yet.
std::string FeedNotice(int status, const std::string& notice);

// The page with every release's notes, on the site the feed comes from; empty for a feed that isn't GitHub's.
std::string ReleasesPage(const std::string& feed);

}  // namespace argo::core
