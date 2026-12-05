#include "shell/app.h"

#include "include/base/cef_logging.h"
#include "include/cef_command_line.h"
#include "include/wrapper/cef_helpers.h"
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
  // A page to open may be passed as the only argument ("argo.exe example.com").
  std::string first;
  CefRefPtr<CefCommandLine> command_line = CefCommandLine::GetGlobalCommandLine();
  CefCommandLine::ArgumentList args;
  command_line->GetArguments(args);
  if (!args.empty()) first = args.front().ToString();
  if (!check_file_.empty()) {
    LOG(WARNING) << "check: context ready, " << args.size() << " argument(s), command line "
                 << command_line->GetCommandLineString().ToString();
  }
  BrowserWindow::Open(first, check_file_);
}

}  // namespace argo
