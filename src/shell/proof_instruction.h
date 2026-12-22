// Argo Proof's "Type or speak an instruction" (the Mac's extension popup): a small window over the browser window,
// where an instruction for the selected words is typed or spoken. The words stay in this window: only one of three
// styles (warmer, shorter, plain) goes to `chose`. Speech is Argo Speak's: argo-speak.exe hears it on this PC.
// Escape closes it. One at a time.
#pragma once

#include <functional>
#include <memory>
#include <string>

#include "include/cef_client.h"
#include "include/views/cef_browser_view.h"
#include "include/views/cef_window.h"
#include "shell/speak.h"

namespace argo {

class ProofInstruction : public CefWindowDelegate,
                         public CefBrowserViewDelegate,
                         public CefClient,
                         public CefDisplayHandler,
                         public CefLifeSpanHandler,
                         public CefLoadHandler {
 public:
  // `chose`: the style, once, or empty when the window closed without one. `install`: the English model is wanted.
  // False when its files are missing.
  static bool Open(CefRefPtr<CefWindow> parent, bool checking, std::function<void()> install,
                   std::function<void(const std::string&)> chose);
  // Whether one is open over `parent`.
  static bool OpenOver(CefRefPtr<CefWindow> parent);
  // Closes the open one without a word to its `chose`.
  static void CloseOpen();

  // CefWindowDelegate
  void OnWindowCreated(CefRefPtr<CefWindow> window) override;
  void OnWindowDestroyed(CefRefPtr<CefWindow> window) override;
  CefRefPtr<CefWindow> GetParentWindow(CefRefPtr<CefWindow> window, bool* is_menu, bool* can_activate_menu) override {
    return parent_;
  }
  bool CanResize(CefRefPtr<CefWindow> window) override { return false; }
  bool CanMinimize(CefRefPtr<CefWindow> window) override { return false; }
  bool CanMaximize(CefRefPtr<CefWindow> window) override { return false; }
  bool OnAccelerator(CefRefPtr<CefWindow> window, int command_id) override;

  // CefBrowserViewDelegate
  cef_runtime_style_t GetBrowserRuntimeStyle() override { return CEF_RUNTIME_STYLE_ALLOY; }

  // CefClient
  CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
  CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
  CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }

  // CefDisplayHandler: the page's buttons, as console lines with this window's own mark.
  bool OnConsoleMessage(CefRefPtr<CefBrowser> browser, cef_log_severity_t level, const CefString& message,
                        const CefString& source, int line) override;

  // CefLoadHandler
  void OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int http_status_code) override;

  // CefLifeSpanHandler: it opens nothing.
  bool OnBeforePopup(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int popup_id,
                     const CefString& target_url, const CefString& target_frame_name,
                     CefLifeSpanHandler::WindowOpenDisposition target_disposition, bool user_gesture,
                     const CefPopupFeatures& popupFeatures, CefWindowInfo& windowInfo, CefRefPtr<CefClient>& client,
                     CefBrowserSettings& settings, CefRefPtr<CefDictionaryValue>& extra_info,
                     bool* no_javascript_access) override {
    return true;
  }

 private:
  ProofInstruction(CefRefPtr<CefWindow> parent, std::string mark, std::string html, bool checking,
                   std::function<void()> install, std::function<void(const std::string&)> chose)
      : parent_(parent), mark_(std::move(mark)), html_(std::move(html)), checking_(checking),
        install_(std::move(install)), chose_(std::move(chose)) {}

  void Said(const std::string& line);
  void Finish(const std::string& style);
  // Speech's state on the page: ProofInstructionSpeech.
  void Show(const std::string& state, const std::string& detail = std::string());
  void ShowModel();
  void Listen();
  void StopListening();  // what was said is heard
  void Quiet();          // it isn't
  void Heard(int serial, const std::string& line);

  CefRefPtr<CefWindow> parent_;
  std::string mark_;
  std::string html_;
  bool checking_ = false;
  std::function<void()> install_;
  std::function<void(const std::string&)> chose_;
  CefRefPtr<CefWindow> window_;
  CefRefPtr<CefBrowserView> page_;
  std::shared_ptr<SpeakProcess> process_;
  bool stopping_ = false;
  int serial_ = 0;  // one recording; a line or timer of an older one does nothing

  IMPLEMENT_REFCOUNTING(ProofInstruction);
};

}  // namespace argo
