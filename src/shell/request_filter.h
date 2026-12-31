// Asks ArgoCore's blocker about each request a page makes, before it leaves:
// a blocked request is cancelled before any DNS lookup or connection. Counts
// what it stopped by type only; addresses are never kept or logged.
//
// CEF calls this on its network (IO) thread.
#pragma once

#include <array>
#include <atomic>
#include <functional>
#include <string>

#include "include/cef_request_handler.h"
#include "include/cef_resource_request_handler.h"
#include "shell/page_asks.h"

namespace argo {

class RequestFilter : public CefRequestHandler, public CefResourceRequestHandler {
 public:
  // `trace`: the build's website check, which logs each block's type.
  explicit RequestFilter(bool trace) : trace_(trace) {}
  // A window the check opens later (incognito, blank, Stronghold) logs its steps too.
  void set_trace(bool trace) { trace_ = trace; }

  // Who asks the person for the window: links to other apps and servers' sign-ins. Set once, before any page.
  void set_asks(CefRefPtr<PageAsks> asks) { asks_ = asks; }

  // Where a link clicked with a key held or the middle button opens: `open` gives false for as any click. Set back to
  // none before its window goes.
  using LinkClicked = std::function<bool(CefRefPtr<CefBrowser>, const std::string& url, int disposition, bool gesture)>;
  void set_link_clicked(LinkClicked clicked) { link_clicked_ = std::move(clicked); }

  // CefRequestHandler
  bool OnOpenURLFromTab(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, const CefString& target_url,
                        CefRequestHandler::WindowOpenDisposition target_disposition, bool user_gesture) override {
    return link_clicked_ && link_clicked_(browser, target_url.ToString(), static_cast<int>(target_disposition), user_gesture);
  }
  // A server wants a user name and password. IO thread.
  bool GetAuthCredentials(CefRefPtr<CefBrowser> browser, const CefString& origin_url, bool isProxy, const CefString& host,
                          int port, const CefString& realm, const CefString& scheme,
                          CefRefPtr<CefAuthCallback> callback) override;
  // Each frame's navigation: its site's shield settings first (site_shield.h).
  bool OnBeforeBrowse(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, CefRefPtr<CefRequest> request,
                      bool user_gesture, bool is_redirect) override;
  // A page's process ended: the engine leaves its view blank, so the window asks to load it again.
  void OnRenderProcessTerminated(CefRefPtr<CefBrowser> browser, TerminationStatus status, int error_code,
                                 const CefString& error_string) override;
  CefRefPtr<CefResourceRequestHandler> GetResourceRequestHandler(
      CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, CefRefPtr<CefRequest> request,
      bool is_navigation, bool is_download, const CefString& request_initiator,
      bool& disable_default_handling) override;

  // CefResourceRequestHandler
  ReturnValue OnBeforeResourceLoad(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                                   CefRefPtr<CefRequest> request,
                                   CefRefPtr<CefCallback> callback) override;

  // "12 blocked: 7 script, 5 image", or "nothing blocked".
  std::string Summary() const;

  // Adds what every window's filter stopped since it was last asked to blocking-savings.json, and gives Settings' line
  // of what that saved. UI thread.
  static std::string KeepSavings();

 private:
  static constexpr size_t kTypes = 32;
  std::array<std::atomic<int>, kTypes> blocked_{};
  bool trace_;
  CefRefPtr<PageAsks> asks_;
  LinkClicked link_clicked_;

  IMPLEMENT_REFCOUNTING(RequestFilter);
};

}  // namespace argo
