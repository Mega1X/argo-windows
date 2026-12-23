#include "shell/page_asks.h"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#include <shlwapi.h>
#endif

#include <algorithm>
#include <utility>

#include "core/address.h"
#include "include/base/cef_callback.h"
#include "include/base/cef_logging.h"
#include "include/cef_request_context.h"
#include "include/cef_task.h"
#include "include/wrapper/cef_closure_task.h"
#include "include/wrapper/cef_helpers.h"

namespace argo {
namespace {

#define ASKS_TRACE(msg)                             \
  do {                                              \
    if (checking_) LOG(WARNING) << "check: " << msg; \
  } while (false)

constexpr uint32_t kMicrophone = CEF_MEDIA_PERMISSION_DEVICE_AUDIO_CAPTURE;
constexpr uint32_t kCamera = CEF_MEDIA_PERMISSION_DEVICE_VIDEO_CAPTURE;

// Who asks: the page's own site, which lets its embeds ask in its name (Permissions Policy), as Chromium shows it.
std::string AskingOrigin(CefRefPtr<CefBrowser> browser, const std::string& requesting) {
  CefRefPtr<CefFrame> main = browser->GetMainFrame();
  const std::string page = main ? core::OriginOf(main->GetURL().ToString()) : std::string();
  return page.empty() ? requesting : page;
}

// What was answered before for each device in `bits`: BLOCK when any is blocked, ALLOW when all are allowed.
cef_content_setting_values_t DeviceSetting(CefRefPtr<CefBrowser> browser, const std::string& origin, uint32_t bits) {
  CefRefPtr<CefRequestContext> context = browser->GetHost()->GetRequestContext();
  bool all = true;
  for (const auto& [bit, type] : {std::pair{kMicrophone, CEF_CONTENT_SETTING_TYPE_MEDIASTREAM_MIC},
                                  std::pair{kCamera, CEF_CONTENT_SETTING_TYPE_MEDIASTREAM_CAMERA}}) {
    if (!(bits & bit)) continue;
    const cef_content_setting_values_t value = context->GetContentSetting(origin, origin, type);
    if (value == CEF_CONTENT_SETTING_VALUE_BLOCK) return value;
    if (value != CEF_CONTENT_SETTING_VALUE_ALLOW) all = false;
  }
  return all ? CEF_CONTENT_SETTING_VALUE_ALLOW : CEF_CONTENT_SETTING_VALUE_ASK;
}

void KeepDeviceSetting(CefRefPtr<CefBrowser> browser, const std::string& origin, uint32_t bits, bool allow) {
  CefRefPtr<CefRequestContext> context = browser->GetHost()->GetRequestContext();
  const cef_content_setting_values_t value = allow ? CEF_CONTENT_SETTING_VALUE_ALLOW : CEF_CONTENT_SETTING_VALUE_BLOCK;
  if (bits & kMicrophone) context->SetContentSetting(origin, origin, CEF_CONTENT_SETTING_TYPE_MEDIASTREAM_MIC, value);
  if (bits & kCamera) context->SetContentSetting(origin, origin, CEF_CONTENT_SETTING_TYPE_MEDIASTREAM_CAMERA, value);
}

#if defined(_WIN32)
std::wstring Wide(const std::string& text) {
  const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
  std::wstring wide(length > 0 ? length : 0, L'\0');
  if (length > 0) MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), length);
  return wide;
}
#endif

// The app Windows opens `url` with, by name; empty when there is none.
std::string AppFor(const std::string& url) {
#if defined(_WIN32)
  const std::wstring scheme = Wide(url.substr(0, url.find(':')));
  wchar_t name[256] = {};
  DWORD size = 256;
  if (AssocQueryStringW(ASSOCF_IS_PROTOCOL, ASSOCSTR_FRIENDLYAPPNAME, scheme.c_str(), nullptr, name, &size) != S_OK) return {};
  return CefString(std::wstring(name)).ToString();
#else
  return {};
#endif
}

bool HandToWindows(const std::string& url) {
#if defined(_WIN32)
  return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", Wide(url).c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
#else
  return false;
#endif
}

}  // namespace

// ---- The questions, one at a time --------------------------------------------

void PageAsks::Add(Ask ask) {
  ask.id = next_ask_++;
  asks_.push_back(std::move(ask));
  // Outside the engine's call, which may be halfway through a navigation.
  CefPostTask(TID_UI, base::BindOnce(&PageAsks::Next, CefRefPtr<PageAsks>(this)));
}

void PageAsks::Next() {
  CEF_REQUIRE_UI_THREAD();
  if (!host_.window) return;
  if (sheet_) {
    const auto on = std::find_if(asks_.begin(), asks_.end(), [&](const Ask& a) { return a.id == sheet_ask_; });
    if (on != asks_.end() && host_.shown(on->browser)) return;
    // Its tab went behind: the question waits for it there.
    ASKS_TRACE("asks: steps aside");
    std::exchange(sheet_, nullptr)->Withdraw();
    sheet_ask_ = 0;
  }
  const auto next = std::find_if(asks_.begin(), asks_.end(), [&](const Ask& a) { return host_.shown(a.browser); });
  if (next == asks_.end()) return;
  const int id = next->id;
  const core::PageQuestion question = next->question;
  const bool sign_in = next->kind == Kind::kSignIn;
  host_.before();
  sheet_ask_ = id;
  CefRefPtr<PageAsks> self(this);
  sheet_ = AskSheet::Open(host_.window(), question, sign_in, checking_,
                          [self, id](AskAnswer answer, const std::string& user, const std::string& password) {
                            self->Answered(id, answer, user, password);
                          });
}

void PageAsks::Answered(int id, AskAnswer answer, const std::string& user, const std::string& password) {
  if (sheet_ask_ == id) {
    sheet_ = nullptr;
    sheet_ask_ = 0;
  }
  const auto it = std::find_if(asks_.begin(), asks_.end(), [&](const Ask& a) { return a.id == id; });
  if (it != asks_.end()) {
    const Ask ask = std::move(*it);
    asks_.erase(it);
    ask.answered(answer, user, password);
  }
  CefPostTask(TID_UI, base::BindOnce(&PageAsks::Next, CefRefPtr<PageAsks>(this)));
}

void PageAsks::Drop(const std::function<bool(const Ask&)>& which) {
  std::vector<Ask> gone;  // let go at the end: their callbacks may call back here
  for (auto it = asks_.begin(); it != asks_.end();) {
    if (!which(*it)) {
      ++it;
      continue;
    }
    if (it->id == sheet_ask_ && sheet_) {
      std::exchange(sheet_, nullptr)->Withdraw();
      sheet_ask_ = 0;
    }
    gone.push_back(std::move(*it));
    it = asks_.erase(it);
  }
  if (!gone.empty() && host_.window) CefPostTask(TID_UI, base::BindOnce(&PageAsks::Next, CefRefPtr<PageAsks>(this)));
}

void PageAsks::TabShown() {
  if (!asks_.empty()) Next();
}

void PageAsks::PageLeft(int browser_id) {
  app_asked_.erase(browser_id);
  std::erase_if(dismissed_, [&](const auto& d) { return d.first == browser_id; });
  Drop([&](const Ask& a) { return a.browser->GetIdentifier() == browser_id; });
}

void PageAsks::Close() {
  host_ = Host();
  Drop([](const Ask&) { return true; });
  navigated_.clear();
}

// ---- Permissions ---------------------------------------------------------------

bool PageAsks::OnRequestMediaAccessPermission(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                                              const CefString& requesting_origin, uint32_t requested_permissions,
                                              CefRefPtr<CefMediaAccessCallback> callback) {
  const uint32_t bits = requested_permissions;
  const int browser_id = browser->GetIdentifier();
  const std::string origin = AskingOrigin(browser, requesting_origin.ToString());
  const core::PageQuestion question = core::AskMedia(origin, bits);
  // The screen is asked about every time; the camera and microphone as they were answered before.
  const bool devices = (bits & ~(kMicrophone | kCamera)) == 0;
  const cef_content_setting_values_t kept =
      devices ? DeviceSetting(browser, origin, bits) : CEF_CONTENT_SETTING_VALUE_ASK;
  if (question.title.empty() || !Known(browser) || kept == CEF_CONTENT_SETTING_VALUE_BLOCK ||
      (devices && dismissed_.count({browser_id, bits}))) {
    ASKS_TRACE("asks: " << origin << " refused (" << bits << ")");
    callback->Cancel();
    return true;
  }
  if (kept == CEF_CONTENT_SETTING_VALUE_ALLOW) {
    ASKS_TRACE("asks: " << origin << " was allowed before (" << bits << ")");
    callback->Continue(bits);
    return true;
  }
  Ask ask;
  ask.kind = Kind::kMedia;
  ask.browser = browser;
  ask.question = question;
  CefRefPtr<PageAsks> self(this);
  ask.answered = [self, browser, browser_id, origin, bits, devices, callback](AskAnswer answer, const std::string&,
                                                                            const std::string&) {
    if (devices) {
      if (answer == AskAnswer::kDismissed) {
        self->dismissed_.insert({browser_id, bits});
      } else {
        KeepDeviceSetting(browser, origin, bits, answer == AskAnswer::kYes);
      }
    }
    if (answer == AskAnswer::kYes) {
      callback->Continue(bits);
    } else {
      callback->Cancel();
    }
  };
  Add(std::move(ask));
  return true;
}

bool PageAsks::OnShowPermissionPrompt(CefRefPtr<CefBrowser> browser, uint64_t prompt_id,
                                      const CefString& requesting_origin, uint32_t requested_permissions,
                                      CefRefPtr<CefPermissionPromptCallback> callback) {
  const core::PageQuestion question = core::AskPermission(requesting_origin.ToString(), requested_permissions);
  if (question.title.empty() || !Known(browser)) {
    callback->Continue(CEF_PERMISSION_RESULT_IGNORE);
    return true;
  }
  Ask ask;
  ask.browser = browser;
  ask.prompt = prompt_id;
  ask.question = question;
  // The engine keeps an answer for the site, and stops asking after a few that were closed.
  ask.answered = [callback](AskAnswer answer, const std::string&, const std::string&) {
    callback->Continue(answer == AskAnswer::kYes  ? CEF_PERMISSION_RESULT_ACCEPT
                       : answer == AskAnswer::kNo ? CEF_PERMISSION_RESULT_DENY
                                                  : CEF_PERMISSION_RESULT_DISMISS);
  };
  Add(std::move(ask));
  return true;
}

void PageAsks::OnDismissPermissionPrompt(CefRefPtr<CefBrowser> browser, uint64_t prompt_id,
                                         cef_permission_request_result_t result) {
  // Also called for an answer, whose ask is out of the list by then.
  Drop([&](const Ask& a) { return a.kind == Kind::kPermission && a.prompt == prompt_id; });
}

// static
bool PageAsks::ResetSite(CefRefPtr<CefBrowser> browser, const std::string& url) {
  const std::string origin = core::OriginOf(url);
  CefRefPtr<CefRequestContext> context = browser ? browser->GetHost()->GetRequestContext() : nullptr;
  if (origin.empty() || !context) return false;
  for (cef_content_setting_types_t type :
       {CEF_CONTENT_SETTING_TYPE_MEDIASTREAM_MIC, CEF_CONTENT_SETTING_TYPE_MEDIASTREAM_CAMERA,
        CEF_CONTENT_SETTING_TYPE_GEOLOCATION, CEF_CONTENT_SETTING_TYPE_NOTIFICATIONS,
        CEF_CONTENT_SETTING_TYPE_CLIPBOARD_READ_WRITE, CEF_CONTENT_SETTING_TYPE_MIDI_SYSEX,
        CEF_CONTENT_SETTING_TYPE_IDLE_DETECTION, CEF_CONTENT_SETTING_TYPE_WINDOW_MANAGEMENT,
        CEF_CONTENT_SETTING_TYPE_LOCAL_FONTS, CEF_CONTENT_SETTING_TYPE_AUTOMATIC_DOWNLOADS,
        CEF_CONTENT_SETTING_TYPE_LOCAL_NETWORK, CEF_CONTENT_SETTING_TYPE_LOOPBACK_NETWORK}) {
    context->SetContentSetting(origin, origin, type, CEF_CONTENT_SETTING_VALUE_DEFAULT);
  }
  return true;
}

// ---- A server's sign-in ----------------------------------------------------------

void PageAsks::Navigating(CefRefPtr<CefBrowser> browser, const std::string& url, bool is_redirect) {
  CEF_REQUIRE_UI_THREAD();
  const int browser_id = browser->GetIdentifier();
  navigated_[browser_id] = url;
  if (is_redirect) return;
  // Going somewhere else drops the sign-in of the page that was on its way.
  Drop([&](const Ask& a) { return a.kind == Kind::kSignIn && a.browser->GetIdentifier() == browser_id; });
}

void PageAsks::SignIn(CefRefPtr<CefBrowser> browser, const std::string& origin, bool is_proxy, const std::string& host,
                      int port, CefRefPtr<CefAuthCallback> callback) {
  CefPostTask(TID_UI, base::BindOnce(&PageAsks::SignInAsked, CefRefPtr<PageAsks>(this), browser, origin, is_proxy, host,
                                     port, callback));
}

void PageAsks::SignInAsked(CefRefPtr<CefBrowser> browser, const std::string& origin, bool is_proxy,
                           const std::string& host, int port, CefRefPtr<CefAuthCallback> callback) {
  const core::PageQuestion question =
      browser ? core::AskSignIn(host, port, is_proxy, navigated_[browser->GetIdentifier()], origin) : core::PageQuestion();
  if (question.title.empty() || !Known(browser)) {
    ASKS_TRACE("asks: sign-in for " << host << " not asked");
    callback->Cancel();
    return;
  }
  Ask ask;
  ask.kind = Kind::kSignIn;
  ask.browser = browser;
  ask.question = question;
  ask.answered = [callback](AskAnswer answer, const std::string& user, const std::string& password) {
    if (answer == AskAnswer::kYes) {
      callback->Continue(user, password);
    } else {
      callback->Cancel();
    }
  };
  Add(std::move(ask));
}

// ---- Links to other apps -----------------------------------------------------------

bool PageAsks::TakesAppLink(CefRefPtr<CefBrowser> browser, const std::string& url, bool user_gesture) {
  CEF_REQUIRE_UI_THREAD();
  const std::string kind = core::AppLinkKind(url);
  if (kind == "page") return false;
  const std::string scheme = url.substr(0, url.find(':'));
  const std::string handed = kind == "refuse" ? std::string() : core::AppLinkHanded(url);
  if (handed.empty() || !Known(browser)) {
    ASKS_TRACE("app link: " << scheme << " refused");
    return true;
  }
  // Without a click a page asks once, until a page loads again (the Mac's RedirectGuard).
  if (!user_gesture && !app_asked_.insert(browser->GetIdentifier()).second) {
    ASKS_TRACE("app link: " << scheme << " asked once already");
    return true;
  }
  const std::string app = AppFor(handed);
  if (app.empty()) {
    ASKS_TRACE("app link: no app for " << scheme);
    if (host_.notice && host_.shown(browser)) host_.notice("No app on this PC opens " + scheme.substr(0, 40) + " links");
    return true;
  }
  if (kind == "open") {
    OpenApp(browser, handed);
    return true;
  }
  Ask ask;
  ask.kind = Kind::kApp;
  ask.browser = browser;
  CefRefPtr<CefFrame> main = browser->GetMainFrame();
  ask.question = core::AskOpenApp(app, main ? main->GetURL().ToString() : std::string());
  CefRefPtr<PageAsks> self(this);
  ask.answered = [self, browser, handed](AskAnswer answer, const std::string&, const std::string&) {
    if (answer == AskAnswer::kYes) self->OpenApp(browser, handed);
  };
  Add(std::move(ask));
  return true;
}

void PageAsks::OpenApp(CefRefPtr<CefBrowser> browser, const std::string& url) {
  if (checking_) {
    // The website check looks no further: another app over Argo would take its keys.
    LOG(WARNING) << "check: app link: handed over " << url.substr(0, 80);
  } else if (!HandToWindows(url)) {
    if (host_.notice) host_.notice("The app couldn\xE2\x80\x99t be opened");
    return;
  }
  // A tab opened only for the link never showed a page: it goes, as the Mac's closesRequester.
  CefRefPtr<CefFrame> main = browser->GetMainFrame();
  const std::string page = main ? main->GetURL().ToString() : std::string("gone");
  if (browser->IsPopup() && !browser->CanGoBack() && (page.empty() || page == "about:blank")) {
    browser->GetHost()->CloseBrowser(false);
  }
}

}  // namespace argo
