// The browser process: starts Argo's window once CEF is ready.
#pragma once

#include <string>

#include "include/cef_app.h"
#include "include/cef_request_context.h"

namespace argo {

// Settings > Privacy > "Always use secure connections" on `context`: the global one
// at start, and each space profile's once it's ready. Logs what the engine took.
void ApplyHttpsOnly(CefRefPtr<CefRequestContext> context);

// The same on the global context and every space profile's made so far, after
// the settings page changed it.
void ApplyHttpsOnlyEverywhere();

// The context of a space's profile: its own cookies and site storage in the engine's
// folder `folder` ("Profile <id>"), made once and kept. Empty: the global context.
CefRefPtr<CefRequestContext> ProfileContext(const std::string& folder);

// The Mac's View > Appearance for websites on `context`: Chromium's colour mode,
// which pages' prefers-color-scheme follows. Logs what the engine took.
void ApplyWebsiteAppearance(CefRefPtr<CefRequestContext> context);
// The same on every context made so far, after the setting changed.
void ApplyWebsiteAppearanceEverywhere();

// The incognito windows' profile: one for every incognito window open, kept in
// memory only (no folder), so its cookies, storage and cache never reach the disk.
CefRefPtr<CefRequestContext> IncognitoContext();
// The last incognito window closed: the next one starts with an empty profile.
void ReleaseIncognitoContext();

// New Stronghold Window's profile: one for every Stronghold window open, in memory only and apart from the incognito
// windows' and every space's. Every site in it is shielded, and it always loads pages over HTTPS.
CefRefPtr<CefRequestContext> StrongholdContext();
// The last Stronghold window closed: the next one starts with an empty profile.
void ReleaseStrongholdContext();
// Whether `context` is Stronghold's.
bool IsStrongholdContext(CefRefPtr<CefRequestContext> context);

class ArgoApp : public CefApp, public CefBrowserProcessHandler {
 public:
  // `network_sandbox_off`: Chromium's network service runs outside its sandbox,
  // for when Windows wouldn't let the sandbox read Argo's folder.
  // `first_page`: what the first tab opens (an address or a search), or empty
  // for the start page. `check_file`: see BrowserWindow::Open.
  ArgoApp(bool network_sandbox_off, std::string first_page, std::string check_file)
      : network_sandbox_off_(network_sandbox_off),
        first_page_(std::move(first_page)),
        check_file_(std::move(check_file)) {}

  // CefApp
  CefRefPtr<CefBrowserProcessHandler> GetBrowserProcessHandler() override { return this; }
  // Argo Proof's engine page (argo-proof://offline), the same in every process.
  void OnRegisterCustomSchemes(CefRawPtr<CefSchemeRegistrar> registrar) override;
  void OnBeforeCommandLineProcessing(const CefString& process_type,
                                     CefRefPtr<CefCommandLine> command_line) override;

  // CefBrowserProcessHandler
  void OnContextInitialized() override;
  // Argo launched again while it runs (a link from another app, or the Start menu):
  // its page opens where Settings ▸ Links says, a Little Window by default.
  bool OnAlreadyRunningAppRelaunch(CefRefPtr<CefCommandLine> command_line,
                                   const CefString& current_directory) override;

 private:
  bool network_sandbox_off_;
  std::string first_page_;
  std::string check_file_;
  IMPLEMENT_REFCOUNTING(ArgoApp);
};

}  // namespace argo
