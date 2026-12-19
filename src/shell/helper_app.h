// Argo's side of the engine's helper processes (renderer, GPU, network), which do
// their work in CefExecuteProcess.
#pragma once

#include "include/cef_app.h"
#include "include/cef_render_process_handler.h"

namespace argo {

class HelperApp : public CefApp, public CefRenderProcessHandler {
 public:
  // CefApp
  CefRefPtr<CefRenderProcessHandler> GetRenderProcessHandler() override { return this; }
  // Argo Proof's engine page (argo-proof://offline), the same in every process.
  void OnRegisterCustomSchemes(CefRawPtr<CefSchemeRegistrar> registrar) override;
  void OnBeforeCommandLineProcessing(const CefString& process_type,
                                     CefRefPtr<CefCommandLine> command_line) override;

  // CefRenderProcessHandler: in a renderer for a shielded site (started without the
  // JIT), each world loses WebGPU as it's made (core/shield.h).
  void OnContextCreated(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                        CefRefPtr<CefV8Context> context) override;

 private:
  bool jitless_ = false;
  IMPLEMENT_REFCOUNTING(HelperApp);
};

}  // namespace argo
