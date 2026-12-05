// The browser process: starts Argo's window once CEF is ready.
#pragma once

#include <string>

#include "include/cef_app.h"

namespace argo {

class ArgoApp : public CefApp, public CefBrowserProcessHandler {
 public:
  ArgoApp() = default;

  // CefApp
  CefRefPtr<CefBrowserProcessHandler> GetBrowserProcessHandler() override { return this; }
  void OnBeforeCommandLineProcessing(const CefString& process_type,
                                     CefRefPtr<CefCommandLine> command_line) override;

  // CefBrowserProcessHandler
  void OnContextInitialized() override;

 private:
  IMPLEMENT_REFCOUNTING(ArgoApp);
};

}  // namespace argo
