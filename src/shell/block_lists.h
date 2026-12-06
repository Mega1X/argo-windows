// Settings > Privacy's downloaded lists (EasyList, EasyPrivacy and uBlock's
// filters unless settings.json says otherwise), as the Mac fetches them: at
// launch the kept copies are loaded into the blocker, then each list that has no
// copy or an old one is fetched from its publisher, one at a time, kept by
// ArgoCore in the data folder's Blocklists folder, and the blocker is loaded
// again. Checked again every six hours. No cookies or credentials go with a fetch.
#pragma once

namespace argo {

// Starts it. Call once, on the UI thread, when the request context is ready.
void StartBlockLists();

// Whether launch's round has finished: copies loaded, due lists fetched or
// failed, and the blocker loaded again. The build's website check waits for it.
bool BlockListsSettled();

}  // namespace argo
