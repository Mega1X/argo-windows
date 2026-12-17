#include "shell/page_lens.h"

namespace argo {

bool LensPage::OnConsoleMessage(CefRefPtr<CefBrowser> browser, cef_log_severity_t level, const CefString& message,
                                const CefString& source, int line) {
  const std::string text = message.ToString();
  // Only the lens page's own lines, which start with the window's mark.
  if (text.size() <= mark_.size() + 1 || text.compare(0, mark_.size() + 1, mark_ + " ") != 0) return true;
  if (said_) said_(text.substr(mark_.size() + 1));
  return true;
}

void LensPage::OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int http_status_code) {
  if (frame->IsMain() && loaded_) loaded_();
}

}  // namespace argo
