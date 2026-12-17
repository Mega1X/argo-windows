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

// The key's name as the lens takes it ("ArrowLeft"), empty for any other key.
std::string LensKeyName(int code) {
  switch (code) {
    case 0x25: return "ArrowLeft";
    case 0x26: return "ArrowUp";
    case 0x27: return "ArrowRight";
    case 0x28: return "ArrowDown";
    default: return std::string();
  }
}

bool LensPage::OnPreKeyEvent(CefRefPtr<CefBrowser> browser, const CefKeyEvent& event, CefEventHandle os_event,
                             bool* is_keyboard_shortcut) {
  if (event.type != KEYEVENT_RAWKEYDOWN || !said_) return false;
  if (event.windows_key_code == 0x1B) {
    said_("close");
    return true;
  }
  const std::string key = LensKeyName(event.windows_key_code);
  if (key.empty()) return false;
  said_("key " + key + ((event.modifiers & EVENTFLAG_SHIFT_DOWN) ? " shift" : ""));
  return true;
}

void LensPage::OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int http_status_code) {
  if (frame->IsMain() && loaded_) loaded_();
}

}  // namespace argo
