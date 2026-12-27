// Check for Updates (the Mac's App ▸ Check for Updates…). Argo reads its release feed (argo-update.json, published
// with each release beside ArgoSetup.exe), downloads a newer release's installer from the feed's own host with no
// cookies or credentials, and keeps it only when its SHA-256 is the feed's (ArgoCore's WindowsUpdate decides). A kept
// installer runs quietly when Argo quits, or at once with Restart to Update, which opens Argo again after it.
// Argo checks on its own once a day; a build from source (version "dev") never updates.
#pragma once

#include <filesystem>
#include <functional>
#include <string>

namespace argo {

// The feed is read now. `asked`: Check for Updates, whose window says every outcome; otherwise Argo's own check,
// which says only that an update is ready. UI thread.
void CheckForUpdates(bool asked);

// Starts Argo's own daily check. `checking`: the website check, which checks only when asked. UI thread.
void StartUpdateChecks(bool checking);

// Restart to Update: with an update kept, Argo quits, its installer runs and Argo opens again. False when none is.
bool RestartToUpdate();

// What the About window shows: the version that waits for a restart (empty when none does), and what the last check
// said, empty before one.
struct UpdateState {
  std::string ready;
  std::string said;
};
UpdateState CurrentUpdate();
// While set, `changed` hears of every step in place of the browser window's notice; nullptr ends it. UI thread.
void WatchUpdates(std::function<void()> changed);
// Where every release's notes are.
std::string UpdateReleasesPage();

// After CEF has shut down: a kept update's installer starts, quietly. Never in the website check.
void InstallKeptUpdate();

// Argo was opened while its update still installs: running now would hold the files being replaced, and leave half of
// each version. True when this copy should end at once; the installer opens the new one when it's done. Before CEF starts.
bool LeaveToInstaller(const std::filesystem::path& data_dir);

}  // namespace argo
