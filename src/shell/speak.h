// Argo Speak's pieces in the shell (the window's side is BrowserWindow::Speak*, in speak.cc): argo-speak.exe, run
// beside argo.exe with pipes, and the capsule's own page over the tab.
#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "include/cef_client.h"
#include "include/cef_keyboard_handler.h"
#include "include/views/cef_browser_view.h"

namespace argo {

// Where Settings ▸ Speak keeps the English model: SpeakModels in Argo's data folder, as the Mac keeps it in its own.
std::filesystem::path SpeakModelFile();

// One run of argo-speak.exe. Each line it writes goes to `said` on the UI thread, then `ended` once it has exited.
class SpeakProcess {
 public:
  // nullptr when argo-speak.exe can't start (it isn't beside argo.exe, or this isn't Windows).
  static std::shared_ptr<SpeakProcess> Start(const std::vector<std::wstring>& arguments,
                                             std::function<void(const std::string&)> said, std::function<void()> ended);
  ~SpeakProcess();
  // A line on its input ("stop", "cancel").
  void Send(const std::string& line);
  // Ends it at once; nothing more is said.
  void Kill();

  struct Pipes;

 private:
  std::shared_ptr<Pipes> pipes_;
};

// The English model, for any window: "ready", "missing", "bad", "failed" or "downloading" (`progress`: its share).
struct SpeakModel {
  std::string state;
  double progress = 0;
};
SpeakModel SpeakModelNow();

// The capsule's page (ArgoCore's WindowsSpeak.page): reports its buttons as console lines starting with a mark of the
// window's, and Escape as "cancel".
class SpeakReadoutPage : public CefBrowserViewDelegate,
                         public CefClient,
                         public CefDisplayHandler,
                         public CefKeyboardHandler,
                         public CefLifeSpanHandler,
                         public CefLoadHandler {
 public:
  SpeakReadoutPage(std::string mark, std::function<void(const std::string&)> said, std::function<void()> loaded)
      : mark_(std::move(mark)), said_(std::move(said)), loaded_(std::move(loaded)) {}

  cef_runtime_style_t GetBrowserRuntimeStyle() override { return CEF_RUNTIME_STYLE_ALLOY; }
  CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
  CefRefPtr<CefKeyboardHandler> GetKeyboardHandler() override { return this; }
  CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
  CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }

  bool OnConsoleMessage(CefRefPtr<CefBrowser> browser, cef_log_severity_t level, const CefString& message,
                        const CefString& source, int line) override;
  void OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int http_status_code) override;
  bool OnPreKeyEvent(CefRefPtr<CefBrowser> browser, const CefKeyEvent& event, CefEventHandle os_event,
                     bool* is_keyboard_shortcut) override;
  bool OnBeforePopup(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int popup_id,
                     const CefString& target_url, const CefString& target_frame_name,
                     CefLifeSpanHandler::WindowOpenDisposition target_disposition, bool user_gesture,
                     const CefPopupFeatures& popupFeatures, CefWindowInfo& windowInfo, CefRefPtr<CefClient>& client,
                     CefBrowserSettings& settings, CefRefPtr<CefDictionaryValue>& extra_info,
                     bool* no_javascript_access) override {
    return true;
  }

  // The window let the capsule go: nothing more is reported.
  void Detach() {
    said_ = nullptr;
    loaded_ = nullptr;
  }

 private:
  std::string mark_;
  std::function<void(const std::string&)> said_;
  std::function<void()> loaded_;
  IMPLEMENT_REFCOUNTING(SpeakReadoutPage);
};

}  // namespace argo
