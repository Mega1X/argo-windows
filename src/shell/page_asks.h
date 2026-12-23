// What a page asks its browser for, in the window that shows it: permissions (the camera, a location, notifications),
// its server's sign-in and links to other apps. The engine asks for none of these in Argo's tabs, so each becomes an
// AskSheet, one at a time, and only while its tab is shown: a page behind waits its turn, and a page that leaves
// takes its questions with it. A page that stopped working, or doesn't answer, is asked about the same way
// (PageTrouble.swift). The words and what is never asked are ArgoCore's (PageAsks.swift).
//
// UI thread, except SignIn, which the engine calls on its IO thread.
#pragma once

#include <chrono>
#include <deque>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "include/cef_auth_callback.h"
#include "include/cef_permission_handler.h"
#include "include/views/cef_window.h"
#include "shell/ask_sheet.h"

namespace argo {

class PageAsks : public CefPermissionHandler {
 public:
  // The window it asks for. Dropped by Close, before the window goes.
  struct Host {
    std::function<CefRefPtr<CefWindow>()> window;
    std::function<bool(CefRefPtr<CefBrowser>)> known;  // a page of the window, not one loaded ahead
    std::function<bool(CefRefPtr<CefBrowser>)> shown;  // it is on screen
    std::function<std::vector<CefRefPtr<CefBrowser>>()> pages;  // the ones on screen
    std::function<void()> before;                      // a question comes up: a full screen page leaves full screen
    std::function<void(const std::string&)> notice;    // says something for a moment
  };
  PageAsks(Host host, bool checking) : host_(std::move(host)), checking_(checking) {}
  void set_checking(bool checking) { checking_ = checking; }

  // Another tab is shown: its page's questions come up, the last one's step aside.
  void TabShown();
  // Starts watching the pages on screen for one that doesn't answer. Once, when the window has its pages.
  void WatchPages();
  // A page's process ended, by the engine's status. One behind another tab loads again when it's shown.
  void PageStopped(CefRefPtr<CefBrowser> browser, int status);
  // The page in `browser_id` left for another, or `closed`.
  void PageLeft(int browser_id, bool closed = false);
  // The window goes.
  void Close();

  // A navigation starts: the page's own address (its server may ask for a sign-in), and a link to another app, which
  // is taken here (true: the engine drops it).
  void Navigating(CefRefPtr<CefBrowser> browser, const std::string& url, bool is_redirect);
  bool TakesAppLink(CefRefPtr<CefBrowser> browser, const std::string& url, bool user_gesture);
  // The server asks for a user name and password. IO thread.
  void SignIn(CefRefPtr<CefBrowser> browser, const std::string& origin, bool is_proxy, const std::string& host, int port,
              CefRefPtr<CefAuthCallback> callback);

  // Reset Permissions for This Site: what was allowed or blocked for `url`'s origin is asked again.
  static bool ResetSite(CefRefPtr<CefBrowser> browser, const std::string& url);

  // CefPermissionHandler
  bool OnRequestMediaAccessPermission(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                                      const CefString& requesting_origin, uint32_t requested_permissions,
                                      CefRefPtr<CefMediaAccessCallback> callback) override;
  bool OnShowPermissionPrompt(CefRefPtr<CefBrowser> browser, uint64_t prompt_id, const CefString& requesting_origin,
                              uint32_t requested_permissions,
                              CefRefPtr<CefPermissionPromptCallback> callback) override;
  void OnDismissPermissionPrompt(CefRefPtr<CefBrowser> browser, uint64_t prompt_id,
                                 cef_permission_request_result_t result) override;

 private:
  enum class Kind { kPermission, kMedia, kSignIn, kApp, kHung, kStopped };
  struct Ask {
    int id = 0;
    Kind kind = Kind::kPermission;
    CefRefPtr<CefBrowser> browser;
    uint64_t prompt = 0;  // the engine's, for a permission
    core::PageQuestion question;
    AskSheet::Answered answered;
  };
  void Add(Ask ask);
  void Next();
  void Answered(int id, AskAnswer answer, const std::string& user, const std::string& password);
  // Takes out the asks `which` picks, unanswered: letting go of an ask's callback cancels it.
  void Drop(const std::function<bool(const Ask&)>& which);
  void SignInAsked(CefRefPtr<CefBrowser> browser, const std::string& origin, bool is_proxy, const std::string& host,
                   int port, CefRefPtr<CefAuthCallback> callback);
  void AskHung(CefRefPtr<CefBrowser> browser);
  // Loads a page that stopped again, outside the engine's call.
  void LoadAgain(CefRefPtr<CefBrowser> browser);
  void OpenApp(CefRefPtr<CefBrowser> browser, const std::string& url);
  bool Known(CefRefPtr<CefBrowser> browser) const { return browser && host_.known && host_.known(browser); }

  Host host_;
  bool checking_ = false;
  std::deque<Ask> asks_;
  int next_ask_ = 1;
  CefRefPtr<AskSheet> sheet_;
  int sheet_ask_ = 0;                                // the ask on screen
  std::map<int, CefRefPtr<CefBrowser>> stopped_;     // by browser: pages that stopped while behind another tab
  std::set<int> restarting_;                         // pages ended to load them again
  std::set<int> loading_again_;                      // pages that stopped and load again
  std::map<int, std::chrono::steady_clock::time_point> waiting_;  // told to wait for: not asked about before this
  std::map<int, std::string> navigated_;             // by browser: the page last being opened
  std::set<int> app_asked_;                          // asked for another app without a click since its page loaded
  std::set<std::pair<int, uint32_t>> dismissed_;     // camera and microphone questions closed since the page loaded

  IMPLEMENT_REFCOUNTING(PageAsks);
};

}  // namespace argo
