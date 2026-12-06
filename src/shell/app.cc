#include "shell/app.h"

#include "core/argocore.h"
#include "include/cef_request_context.h"
#include "include/cef_values.h"
#include "include/base/cef_logging.h"
#include "include/wrapper/cef_helpers.h"
#include "shell/block_lists.h"
#include "shell/browser_window.h"

namespace argo {

void ArgoApp::OnBeforeCommandLineProcessing(const CefString& process_type,
                                            CefRefPtr<CefCommandLine> command_line) {
  if (!process_type.empty()) return;  // only the browser process
  // No first-run or default-browser prompts from the engine.
  command_line->AppendSwitch("no-first-run");
  command_line->AppendSwitch("no-default-browser-check");
  if (network_sandbox_off_) {
    command_line->AppendSwitchWithValue("disable-features", "NetworkServiceSandbox");
  }
}

void ArgoApp::OnContextInitialized() {
  CEF_REQUIRE_UI_THREAD();
  // Whether Argo's own decisions (ArgoCore) are in use, or the C++ stand-ins.
  LOG(WARNING) << "argocore: " << core::ArgoCoreStatus();
  LOG(WARNING) << "argocore: " << core::BlockerStatus();
  // Settings > Privacy > "Always use secure connections": Chrome's HTTPS-Only Mode,
  // as the Mac sets it. Addresses on the local network load as they are.
  {
    CefRefPtr<CefValue> on = CefValue::Create();
    on->SetBool(core::HttpsOnly());
    CefString error;
    CefRefPtr<CefRequestContext> context = CefRequestContext::GetGlobalContext();
    const bool set = context->SetPreference("https_only_mode_enabled", on, error);
    CefRefPtr<CefValue> now = context->GetPreference("https_only_mode_enabled");
    LOG(WARNING) << "argocore: https only " << (core::HttpsOnly() ? "on" : "off")
                 << (set ? "" : ", not set: " + error.ToString())
                 << (now && now->GetBool() ? " (engine: on)" : " (engine: off)");
  }
  // Settings > Privacy's downloaded lists: kept copies, then fetches, off this thread.
  StartBlockLists();
  // A page to open may be passed as an argument ("argo.exe example.com").
  // main.cc reads it from the process's own command line: CEF's copy drops it
  // when command-line switches are turned off.
  if (!check_file_.empty()) {
    LOG(WARNING) << "check: context ready, first page '" << first_page_ << "'";
  }
  BrowserWindow::Open(first_page_, check_file_);
}

}  // namespace argo
