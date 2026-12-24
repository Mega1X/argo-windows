// Settings > Privacy's downloaded lists (EasyList, EasyPrivacy and uBlock's
// filters unless settings.json says otherwise), as the Mac fetches them: at
// launch the kept copies are loaded into the blocker, then each list that has no
// copy or an old one is fetched from its publisher, one at a time, kept by
// ArgoCore in the data folder's Blocklists folder, and the blocker is loaded
// again. Checked again every six hours. No cookies or credentials go with a fetch.
#pragma once

#include <functional>

namespace argo {

// Starts it. Call once, on the UI thread, when the request context is ready.
void StartBlockLists();

// Settings changed the lists: the blocker is loaded again as they are now, then a list without a copy is fetched.
// Changes made meanwhile get a round of their own after this one. UI thread, as the two below.
void BlockListsChanged();
// Update enabled lists: every one is fetched again, however fresh its copy.
void UpdateBlockLists();
bool BlockListsBusy();
// Called when a round starts and ends, for the page that shows it.
void OnBlockLists(std::function<void()> changed);

// Whether launch's round has finished: copies loaded, due lists fetched or
// failed, and the blocker loaded again. The build's website check waits for it.
bool BlockListsSettled();

}  // namespace argo
