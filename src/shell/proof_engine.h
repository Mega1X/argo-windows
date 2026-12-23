// Argo Proof's engine (the Mac's bundled Harper engine, resources/proof/harper): a hidden page of Argo's own at
// https://argo-proof.invalid/index.html (never the network: its files come only from the proof folder beside argo.exe,
// the compiled engine from argo-proof://offline, the address the engine's script takes), in a profile of its own
// ("Proof Engine", which keeps nothing), as the Mac's NativeWorkspace ProofHarper. It checks one paragraph at a time; a
// newer paragraph from the same page takes the place of one still waiting. The page goes after 45 seconds without work
// and comes back when asked.
#pragma once

#include <deque>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>

#include "include/cef_client.h"
#include "include/cef_request_context.h"
#include "include/cef_request_context_handler.h"
#include "include/cef_scheme.h"
#include "include/views/cef_browser_view.h"
#include "include/views/cef_panel.h"

namespace argo {

// The scheme of Proof's engine page, registered in every process (CefApp::OnRegisterCustomSchemes).
void RegisterProofScheme(CefRawPtr<CefSchemeRegistrar> registrar);

// The proof folder beside argo.exe.
std::filesystem::path ProofFolder();

class ProofEngine : public CefBrowserViewDelegate,
                    public CefClient,
                    public CefDisplayHandler,
                    public CefLifeSpanHandler,
                    public CefLoadHandler {
 public:
  // The engine's answer: its suggestions as JSON, or nothing when it failed. `stale`: a newer paragraph from the same
  // page took this one's place.
  using Done = std::function<void(std::optional<std::string> answer, bool stale)>;

  // `host`: the window's panel the hidden page goes in. `trace`: what it does goes in the check log.
  ProofEngine(CefRefPtr<CefPanel> host, bool trace);

  // Runs `expression` (a promise of the suggestions) for the page `key`, and calls `done` once.
  void Check(int key, const std::string& expression, Done done);
  // The window closes: every paragraph waiting fails and the page goes.
  void Close();

  // The engine's profile is ready (its CefRequestContextHandler): its files are served and the JIT allowed.
  void ProfileReady(CefRefPtr<CefRequestContext> context);

  // CefBrowserViewDelegate
  cef_runtime_style_t GetBrowserRuntimeStyle() override { return CEF_RUNTIME_STYLE_ALLOY; }

  // CefClient
  CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
  CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
  CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }

  // CefDisplayHandler: the engine's answers come back as console lines with this page's own mark.
  bool OnConsoleMessage(CefRefPtr<CefBrowser> browser, cef_log_severity_t level, const CefString& message,
                        const CefString& source, int line) override;

  // CefLifeSpanHandler: it opens nothing and plays nothing.
  void OnAfterCreated(CefRefPtr<CefBrowser> browser) override;
  // Its view leaves the window and the page goes with it: the engine's default would close the window it is in.
  bool DoClose(CefRefPtr<CefBrowser> browser) override;
  void OnBeforeClose(CefRefPtr<CefBrowser> browser) override;
  bool OnBeforePopup(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int popup_id,
                     const CefString& target_url, const CefString& target_frame_name,
                     CefLifeSpanHandler::WindowOpenDisposition target_disposition, bool user_gesture,
                     const CefPopupFeatures& popupFeatures, CefWindowInfo& windowInfo, CefRefPtr<CefClient>& client,
                     CefBrowserSettings& settings, CefRefPtr<CefDictionaryValue>& extra_info,
                     bool* no_javascript_access) override {
    return true;
  }

  // CefLoadHandler
  void OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int httpStatusCode) override;
  void OnLoadError(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, ErrorCode errorCode,
                   const CefString& errorText, const CefString& failedUrl) override;

 private:
  struct Job {
    int key = 0;
    int ticket = 0;
    std::string expression;
    Done done;
  };

  void Start();
  void OpenPage();
  void RunNext();
  void Finish(int ticket, std::optional<std::string> answer);
  // The page goes; what waits fails.
  void Reset();
  void ScheduleRelease();

  CefRefPtr<CefPanel> host_;
  bool trace_;
  std::string mark_;
  CefRefPtr<CefRequestContext> context_;
  CefRefPtr<CefBrowserView> view_;
  CefRefPtr<CefBrowser> browser_;
  bool context_ready_ = false;
  bool ready_ = false;
  bool closed_ = false;
  int next_ticket_ = 0;
  int generation_ = 0;  // a new page each time; a timer or answer for an older one does nothing
  std::deque<Job> waiting_;
  std::optional<Job> running_;

  IMPLEMENT_REFCOUNTING(ProofEngine);
};

}  // namespace argo
