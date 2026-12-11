// Argo's side of the engine's helper processes (renderer, GPU, network), which do
// their work in CefExecuteProcess.
#pragma once

#include "include/cef_app.h"

namespace argo {

class HelperApp : public CefApp {
 public:
  // A renderer for a shielded site (started without the JIT) gets no WebGPU, as
  // the Mac's engine gives it none (core/shield.h).
  void OnBeforeCommandLineProcessing(const CefString& process_type,
                                     CefRefPtr<CefCommandLine> command_line) override;

 private:
  IMPLEMENT_REFCOUNTING(HelperApp);
};

}  // namespace argo
