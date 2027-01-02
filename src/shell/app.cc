#include "shell/app.h"

#include <cstdlib>
#include <filesystem>
#include <map>

#include "core/address.h"
#include "core/argocore.h"
#include "core/profile.h"
#include "include/cef_request_context.h"
#include "include/cef_values.h"
#include "include/base/cef_logging.h"
#include "include/wrapper/cef_helpers.h"
#include "shell/agents.h"
#include "shell/block_lists.h"
#include "shell/browser_window.h"
#include "shell/little_window.h"
#include "shell/proof_engine.h"
#include "shell/site_shield.h"
#include "shell/sync.h"
#include "shell/updates.h"

namespace argo {

namespace {
// The page a launch was given, carried to an Argo that already runs.
constexpr char kOpenPageSwitch[] = "argo-open-page";
}  // namespace

void ArgoApp::OnRegisterCustomSchemes(CefRawPtr<CefSchemeRegistrar> registrar) { RegisterProofScheme(registrar); }

void ArgoApp::OnBeforeCommandLineProcessing(const CefString& process_type,
                                            CefRefPtr<CefCommandLine> command_line) {
  if (!process_type.empty()) return;  // only the browser process
  // No first-run or default-browser prompts from the engine.
  command_line->AppendSwitch("no-first-run");
  command_line->AppendSwitch("no-default-browser-check");
  // "Sign in with Google" on Reddit and many other sites asks the browser for the prompt itself (FedCM). The engine
  // shows it through Chrome's own tab, which a page of Argo's doesn't have, and all of Argo went down with it. Without
  // the API a site shows its own sign-in card or button, as it does in Firefox.
  std::string off = "FedCm";
  if (network_sandbox_off_) off += ",NetworkServiceSandbox";
  if (const std::string others = command_line->GetSwitchValue("disable-features").ToString(); !others.empty()) {
    off = others + "," + off;
  }
  command_line->AppendSwitchWithValue("disable-features", off);
  // The website check's page that asks for the camera: a build machine has none, so the engine makes one up.
  if (!check_file_.empty() && std::getenv("ARGO_TEST_FAKE_CAMERA")) {
    command_line->AppendSwitch("use-fake-device-for-media-stream");
  }
  // The website check's screen: a build machine's is at 100%, and people's are at 125% or 150%.
  if (const char* scale = check_file_.empty() ? nullptr : std::getenv("ARGO_TEST_SCALE")) {
    command_line->AppendSwitchWithValue("force-device-scale-factor", scale);
  }
  // When Argo already runs, the engine hands this launch's command line to it, but the engine's copy has
  // lost the plain arguments; the page goes along as a switch of Argo's own (OnAlreadyRunningAppRelaunch).
  if (!first_page_.empty()) command_line->AppendSwitchWithValue(kOpenPageSwitch, first_page_);
}

void ApplyHttpsOnly(CefRefPtr<CefRequestContext> context) {
  CefRefPtr<CefValue> on = CefValue::Create();
  // Stronghold's never turns off.
  on->SetBool(core::HttpsOnly() || IsStrongholdContext(context));
  CefString error;
  const bool set = context->SetPreference("https_only_mode_enabled", on, error);
  CefRefPtr<CefValue> now = context->GetPreference("https_only_mode_enabled");
  LOG(WARNING) << "argocore: https only " << (core::HttpsOnly() || IsStrongholdContext(context) ? "on" : "off")
               << (set ? "" : ", not set: " + error.ToString())
               << (now && now->GetBool() ? " (engine: on)" : " (engine: off)");
}

void ApplyWebsiteAppearance(CefRefPtr<CefRequestContext> context) {
  if (!context) return;
  const int mode = core::WebsiteAppearance();
  const cef_color_variant_t variant =
      mode == 1 ? CEF_COLOR_VARIANT_LIGHT : mode == 2 ? CEF_COLOR_VARIANT_DARK : CEF_COLOR_VARIANT_SYSTEM;
  if (context->GetChromeColorSchemeMode() != variant) context->SetChromeColorScheme(variant, 0);
  LOG(WARNING) << "argocore: website appearance " << (mode == 1 ? "light" : mode == 2 ? "dark" : "automatic");
}

namespace {

// The engine's own pop-up setting allows every site, so each pop-up reaches BrowserWindow::OnBeforePopup, which
// blocks and lists it as the Mac's engine does.
void HandPopupsToArgo(CefRefPtr<CefRequestContext> context) {
  if (!context) return;
  context->SetContentSetting(CefString(), CefString(), CEF_CONTENT_SETTING_TYPE_POPUPS, CEF_CONTENT_SETTING_VALUE_ALLOW);
}

// Sets a profile's preferences once its context is ready.
class ProfileContextHandler : public CefRequestContextHandler {
 public:
  void OnRequestContextInitialized(CefRefPtr<CefRequestContext> context) override {
    ApplyHttpsOnly(context);
    ApplyWebsiteAppearance(context);
    ShieldContext(context);
    HandPopupsToArgo(context);
  }

 private:
  IMPLEMENT_REFCOUNTING(ProfileContextHandler);
};

}  // namespace

namespace {

// The space profiles' contexts made so far, by folder.
std::map<std::string, CefRefPtr<CefRequestContext>>& Contexts() {
  static std::map<std::string, CefRefPtr<CefRequestContext>> contexts;
  return contexts;
}

}  // namespace

// The incognito windows' one profile, in memory only, while one is open.
CefRefPtr<CefRequestContext>& Incognito() {
  static CefRefPtr<CefRequestContext> context;
  return context;
}

// Stronghold's, the same way and apart from it.
CefRefPtr<CefRequestContext>& Stronghold() {
  static CefRefPtr<CefRequestContext> context;
  return context;
}

bool IsStrongholdContext(CefRefPtr<CefRequestContext> context) {
  return context && Stronghold() && context->IsSame(Stronghold());
}

namespace {

// Stronghold's profile: known as Stronghold's before it's set up, even when that comes before CreateContext returns.
class StrongholdContextHandler : public CefRequestContextHandler {
 public:
  void OnRequestContextInitialized(CefRefPtr<CefRequestContext> context) override {
    if (!Stronghold()) Stronghold() = context;
    ApplyHttpsOnly(context);
    ApplyWebsiteAppearance(context);
    ShieldContext(context);
    HandPopupsToArgo(context);
  }

 private:
  IMPLEMENT_REFCOUNTING(StrongholdContextHandler);
};

}  // namespace

void ApplyHttpsOnlyEverywhere() {
  CEF_REQUIRE_UI_THREAD();
  ApplyHttpsOnly(CefRequestContext::GetGlobalContext());
  for (const auto& [folder, context] : Contexts()) {
    if (context) ApplyHttpsOnly(context);
  }
  if (Incognito()) ApplyHttpsOnly(Incognito());
  if (Stronghold()) ApplyHttpsOnly(Stronghold());
}

void ApplyWebsiteAppearanceEverywhere() {
  CEF_REQUIRE_UI_THREAD();
  ApplyWebsiteAppearance(CefRequestContext::GetGlobalContext());
  for (const auto& [folder, context] : Contexts()) {
    if (context) ApplyWebsiteAppearance(context);
  }
  if (Incognito()) ApplyWebsiteAppearance(Incognito());
  if (Stronghold()) ApplyWebsiteAppearance(Stronghold());
}

CefRefPtr<CefRequestContext> IncognitoContext() {
  CEF_REQUIRE_UI_THREAD();
  if (!Incognito()) {
    // No cache path: cookies, storage and cache live in memory and go with the context.
    CefRequestContextSettings settings;
    settings.persist_session_cookies = false;
    Incognito() = CefRequestContext::CreateContext(settings, new ProfileContextHandler());
  }
  return Incognito();
}

void ReleaseIncognitoContext() {
  CEF_REQUIRE_UI_THREAD();
  Incognito() = nullptr;
}

CefRefPtr<CefRequestContext> StrongholdContext() {
  CEF_REQUIRE_UI_THREAD();
  if (!Stronghold()) {
    CefRequestContextSettings settings;
    settings.persist_session_cookies = false;
    Stronghold() = CefRequestContext::CreateContext(settings, new StrongholdContextHandler());
  }
  return Stronghold();
}

void ReleaseStrongholdContext() {
  CEF_REQUIRE_UI_THREAD();
  Stronghold() = nullptr;
}

CefRefPtr<CefRequestContext> ProfileContext(const std::string& folder) {
  CEF_REQUIRE_UI_THREAD();
  if (folder.empty() || folder.find_first_of("/\\.:") != std::string::npos) return nullptr;
  CefRefPtr<CefRequestContext>& context = Contexts()[folder];
  if (!context) {
    // Under the engine's own folder, beside the Default profile's data.
    const std::filesystem::path root = core::PathFromUtf8(CefRequestContext::GetGlobalContext()->GetCachePath().ToString());
    CefRequestContextSettings settings;
    CefString(&settings.cache_path) = core::PathToUtf8(root / core::PathFromUtf8(folder));
    settings.persist_session_cookies = true;
    context = CefRequestContext::CreateContext(settings, new ProfileContextHandler());
  }
  return context;
}

void ArgoApp::OnContextInitialized() {
  CEF_REQUIRE_UI_THREAD();
  // Whether Argo's own decisions (ArgoCore) are in use, or the C++ stand-ins.
  LOG(WARNING) << "argocore: " << core::ArgoCoreStatus();
  LOG(WARNING) << "argocore: " << core::BlockerStatus();
  // Settings > Privacy > "Always use secure connections": Chrome's HTTPS-Only Mode,
  // as the Mac sets it. Addresses on the local network load as they are.
  ApplyHttpsOnly(CefRequestContext::GetGlobalContext());
  // The websites' appearance, as the Mac's View menu sets it.
  ApplyWebsiteAppearance(CefRequestContext::GetGlobalContext());
  // The shield for new sites, as the Mac's engine keeps it.
  ShieldContext(CefRequestContext::GetGlobalContext());
  // The pop-up blocker is Argo's (OnBeforePopup), which lists what it holds back; the engine's own would drop them
  // unseen.
  HandPopupsToArgo(CefRequestContext::GetGlobalContext());
  // Settings > Privacy's downloaded lists: kept copies, then fetches, off this thread.
  StartBlockLists();
  // Check for Updates: Argo's own check, once a day (src/shell/updates.cc).
  StartUpdateChecks(!check_file_.empty());
  // A page to open may be passed as an argument ("argo.exe example.com").
  // main.cc reads it from the process's own command line: CEF's copy drops it
  // when command-line switches are turned off.
  if (!check_file_.empty()) {
    LOG(WARNING) << "check: context ready, first page '" << first_page_ << "'";
  }
  // Agents in Argo, for the person who turned it on.
  StartAgents(!check_file_.empty());
  // Every window open when Argo last closed comes back, as on the Mac.
  BrowserWindow::OpenAtLaunch(first_page_, check_file_);
  // Settings > Sync, for the person who chose a folder.
  StartSync(!check_file_.empty());
}

bool ArgoApp::OnAlreadyRunningAppRelaunch(CefRefPtr<CefCommandLine> command_line,
                                          const CefString& current_directory) {
  CEF_REQUIRE_UI_THREAD();
  // Only a page to open is taken from the new launch, never its switches (the sealed profile).
  std::string page = command_line->GetSwitchValue(kOpenPageSwitch).ToString();
  if (page.empty()) {
    std::vector<CefString> argv;
    command_line->GetArgv(argv);
    std::vector<std::string> args;
    for (size_t i = 1; i < argv.size(); ++i) args.push_back(argv[i].ToString());
    page = core::FirstPageArgument(args);
  }
  const bool checking = !check_file_.empty();
  if (page.empty()) {
    // Argo started again with nothing to open: a window to work in.
    if (checking) {
      LOG(WARNING) << "check: launched again, no page: " << command_line->GetCommandLineString().ToString().substr(0, 300);
    }
    if (!BrowserWindow::ActivateLastUsed()) BrowserWindow::Open(std::string(), std::string());
    return true;
  }
  const std::string url = core::NavigationForTyped(page);
  const core::LinkDestination destination = core::LinkDestinationFor(url);
  if (checking) {
    LOG(WARNING) << "check: link from another app: " << url.substr(0, 80) << ", "
                 << (destination.kind == core::LinkDestination::kLittleWindow ? "little window"
                     : destination.kind == core::LinkDestination::kSpace  ? "space"
                                                                          : "space in use");
  }
  switch (destination.kind) {
    case core::LinkDestination::kLittleWindow:
      if (destination.space.empty()) LittleWindow::OpenLink(url, BrowserWindow::LastUsedSpace(), checking);
      else LittleWindow::Open(url, destination.space, checking);
      break;
    case core::LinkDestination::kSpace:
      BrowserWindow::OpenInSpace(url, destination.space, checking);
      break;
    case core::LinkDestination::kRecentSpace:
      BrowserWindow::OpenInSpace(url, BrowserWindow::LastUsedSpace(), checking);
      break;
  }
  return true;
}

}  // namespace argo
