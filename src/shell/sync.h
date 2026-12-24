// Settings > Sync: the sidebar, the settings and the shortcuts the same on every computer that syncs a folder, through
// OneDrive, Dropbox or a similar service. ArgoCore decides (core::SyncAct); this reads and writes the "Argo" folder off
// the UI thread, looks every 30 seconds, and writes a few seconds after a change here. Argo has no server of its own:
// the service moves the files. Logins, cookies and history stay on each computer.
#pragma once

#include <functional>
#include <string>

namespace argo {

// At launch, once the windows are open. In a website check ARGO_TEST_SYNC names a folder to sync with, and
// ARGO_TEST_SYNC_USE=remote answers the question about a sidebar found there.
void StartSync(bool checking);

// `said` gets what there is to tell the person, if anything.
using SyncSaid = std::function<void(const std::string&)>;

void SyncWith(const std::string& picked, SyncSaid said);  // turns sync on through the "Argo" folder in `picked`
void SyncStop();
void SyncUse(bool remote);  // the answer to which sidebar to keep

// The same files in a folder the person picks.
void SyncExport(const std::string& picked, SyncSaid said);
void SyncFind(const std::string& picked, SyncSaid said);  // Settings then asks before importing
void SyncImport(bool use);

}  // namespace argo
