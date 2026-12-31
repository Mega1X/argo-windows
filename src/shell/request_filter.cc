#include "shell/request_filter.h"

#include <map>

#include "core/argocore.h"
#include "include/base/cef_logging.h"
#include "shell/site_shield.h"

namespace argo {
namespace {

// Chromium's resource type names, as filter lists and ArgoCore use them.
const char* TypeName(cef_resource_type_t type) {
  switch (type) {
    case RT_MAIN_FRAME: return "main_frame";
    case RT_SUB_FRAME: return "subdocument";
    case RT_STYLESHEET: return "stylesheet";
    case RT_SCRIPT: return "script";
    case RT_IMAGE: return "image";
    case RT_FONT_RESOURCE: return "font";
    case RT_OBJECT: return "object";
    case RT_MEDIA: return "media";
    case RT_WORKER:
    case RT_SHARED_WORKER:
    case RT_SERVICE_WORKER: return "worker";
    case RT_PREFETCH: return "prefetch";
    case RT_FAVICON: return "favicon";
    case RT_XHR: return "xmlhttprequest";
    case RT_PING: return "ping";
    case RT_CSP_REPORT: return "csp_report";
    default: return "other";
  }
}

// The Mac engine's bit for a type (BlockedSavings.Kind in ArgoCore).
int TypeBit(cef_resource_type_t type) {
  switch (type) {
    case RT_SUB_FRAME: return 2;
    case RT_STYLESHEET: return 4;
    case RT_SCRIPT: return 8;
    case RT_IMAGE: return 16;
    case RT_FONT_RESOURCE: return 32;
    case RT_OBJECT: return 64;
    case RT_XHR: return 128;
    case RT_PING: return 256;
    case RT_MEDIA: return 512;
    default: return 2048;
  }
}

// What every window's filter stopped since KeepSavings last took it, by type.
std::array<std::atomic<int>, 32> not_kept{};

}  // namespace

bool RequestFilter::OnBeforeBrowse(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                                   CefRefPtr<CefRequest> request, bool user_gesture, bool is_redirect) {
  const std::string url = request->GetURL().ToString();
  if (asks_) {
    if (asks_->TakesAppLink(browser, url, user_gesture)) return true;
    if (frame->IsMain()) asks_->Navigating(browser, url, is_redirect);
  }
  // A plain click on a link, which a pinned tab may show in a Peek (1: the engine's CEF_WOD_CURRENT_TAB).
  if (link_clicked_ && user_gesture && !is_redirect && frame->IsMain() && request->GetMethod() == "GET" &&
      (request->GetTransitionType() & TT_SOURCE_MASK) == TT_LINK && !(request->GetTransitionType() & TT_FORWARD_BACK_FLAG) &&
      link_clicked_(browser, url, 1, true)) {
    return true;
  }
  ShieldNavigation(browser->GetHost()->GetRequestContext(), url, trace_);
  return false;
}

bool RequestFilter::GetAuthCredentials(CefRefPtr<CefBrowser> browser, const CefString& origin_url, bool isProxy,
                                       const CefString& host, int port, const CefString& realm, const CefString& scheme,
                                       CefRefPtr<CefAuthCallback> callback) {
  if (!asks_ || !browser) return false;
  asks_->SignIn(browser, origin_url.ToString(), isProxy, host.ToString(), port, callback);
  return true;
}

void RequestFilter::OnRenderProcessTerminated(CefRefPtr<CefBrowser> browser, TerminationStatus status, int error_code,
                                              const CefString& error_string) {
  // Never the address: the log gets shared.
  LOG(ERROR) << "a page's process ended: status " << status << ", code " << error_code << " " << error_string.ToString();
  if (asks_) asks_->PageStopped(browser, status);
}

CefRefPtr<CefResourceRequestHandler> RequestFilter::GetResourceRequestHandler(
    CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, CefRefPtr<CefRequest> request,
    bool is_navigation, bool is_download, const CefString& request_initiator,
    bool& disable_default_handling) {
  return this;
}

CefResourceRequestHandler::ReturnValue RequestFilter::OnBeforeResourceLoad(
    CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, CefRefPtr<CefRequest> request,
    CefRefPtr<CefCallback> callback) {
  const cef_resource_type_t type = request->GetResourceType();
  if (type == RT_MAIN_FRAME) return RV_CONTINUE;
  // The top-level page the request is made for: what "first-party" is measured against.
  const std::string page = request->GetFirstPartyForCookies().ToString();
  if (type == RT_SUB_FRAME && core::ThirdPartiesWaitOn(page)) {
    // "Load the page first": another site's embed waits for its box to let it go, which adds the release key to
    // its address; the key comes off here, before the request leaves.
    const std::string address = request->GetURL().ToString();
    const std::string released =
        address.find("argo-embed-go") != std::string::npos ? core::ReleasedEmbed(address) : std::string();
    if (!released.empty()) {
      if (trace_) LOG(WARNING) << "check: embed let go: " << core::HeldEmbed(released, page);
      request->SetURL(released);
    } else if (const std::string held = core::HeldEmbed(address, page); !held.empty()) {
      if (trace_) LOG(WARNING) << "check: embed waits: " << held;
      return RV_CANCEL;
    }
  }
  const core::Verdict verdict = core::BlockVerdict(request->GetURL().ToString(), page, TypeName(type));
  if (verdict == core::Verdict::kAllow) return RV_CONTINUE;
  const size_t slot = static_cast<size_t>(type) < kTypes ? static_cast<size_t>(type) : kTypes - 1;
  blocked_[slot].fetch_add(1, std::memory_order_relaxed);
  not_kept[slot].fetch_add(1, std::memory_order_relaxed);
  if (trace_) {
    LOG(WARNING) << "check: blocked " << TypeName(type) << " by "
                 << (verdict == core::Verdict::kDomain ? "domain" : "filter");
  }
  return RV_CANCEL;
}

// static
std::string RequestFilter::KeepSavings() {
  std::map<int, int> stopped;
  for (size_t i = 0; i < not_kept.size(); ++i) {
    if (const int n = not_kept[i].exchange(0, std::memory_order_relaxed)) stopped[TypeBit(static_cast<cef_resource_type_t>(i))] += n;
  }
  return core::KeepBlockedSavings(stopped);
}

std::string RequestFilter::Summary() const {
  int total = 0;
  std::string parts;
  for (size_t i = 0; i < kTypes; ++i) {
    const int n = blocked_[i].load(std::memory_order_relaxed);
    if (n == 0) continue;
    total += n;
    parts += (parts.empty() ? "" : ", ") + std::to_string(n) + " " +
             TypeName(static_cast<cef_resource_type_t>(i));
  }
  if (total == 0) return "nothing blocked";
  return std::to_string(total) + " blocked: " + parts;
}

}  // namespace argo
