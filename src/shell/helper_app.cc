#include "shell/helper_app.h"

#include "core/shield.h"

namespace argo {

void HelperApp::OnBeforeCommandLineProcessing(const CefString& process_type,
                                              CefRefPtr<CefCommandLine> command_line) {
  if (process_type != "renderer" || !command_line) return;
  // Blink reads its features once the renderer starts, after this.
  const std::optional<std::string> disabled = core::ShieldedBlinkFeatures(
      command_line->GetSwitchValue("js-flags").ToString(), command_line->GetSwitchValue("disable-blink-features").ToString());
  if (disabled) command_line->AppendSwitchWithValue("disable-blink-features", *disabled);
}

}  // namespace argo
