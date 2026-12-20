#include "shell/helper_app.h"

#include "core/shield.h"
#include "include/cef_v8.h"
#include "shell/proof_engine.h"

namespace argo {

void HelperApp::OnRegisterCustomSchemes(CefRawPtr<CefSchemeRegistrar> registrar) { RegisterProofScheme(registrar); }

void HelperApp::OnBeforeCommandLineProcessing(const CefString& process_type,
                                              CefRefPtr<CefCommandLine> command_line) {
  if (process_type != "renderer" || !command_line) return;
  jitless_ = core::RendererIsJitless(command_line->GetSwitchValue("js-flags").ToString());
}

void HelperApp::OnContextCreated(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                                 CefRefPtr<CefV8Context> context) {
  if (!jitless_ || !context) return;
  CefRefPtr<CefV8Value> result;
  CefRefPtr<CefV8Exception> exception;
  context->Eval(core::NoWebGpuScript(), CefString(), 0, result, exception);
}

}  // namespace argo
