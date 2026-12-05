// The browser process: starts Argo's window once CEF is ready.
#pragma once

#include <string>

#include "include/cef_app.h"

namespace argo {

class ArgoApp : public CefApp, public CefBrowserProcessHandler {
 public:
  // `network_sandbox_off`: Chromium's network service runs outside its sandbox,
  // for when Windows wouldn't let the sandbox read Argo's folder.
  // `check_file`: see BrowserWindow::Open.
  ArgoApp(bool network_sandbox_off, std::string check_file)
      : network_sandbox_off_(network_sandbox_off), check_file_(std::move(check_file)) {}

  // CefApp
  CefRefPtr<CefBrowserProcessHandler> GetBrowserProcessHandler() override { return this; }
  void OnBeforeCommandLineProcessing(const CefString& process_type,
                                     CefRefPtr<CefCommandLine> command_line) override;

  // CefBrowserProcessHandler
  void OnContextInitialized() override;

 private:
  bool network_sandbox_off_;
  std::string check_file_;
  IMPLEMENT_REFCOUNTING(ArgoApp);
};

}  // namespace argo
