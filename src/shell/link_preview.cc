#include "shell/link_preview.h"

#include <memory>
#include <utility>

#include "include/cef_urlrequest.h"

namespace argo {

namespace {

using Check = std::function<std::string(const std::string& raw, const std::string& base)>;
using Done = std::function<void(const std::string& url, const std::string& body)>;

void Hop(const std::string& url, Check check, int redirects, size_t limit, Done done);

// One hop: a redirect goes on to its checked address; anything else ends the fetch.
class HopFetch : public CefURLRequestClient {
 public:
  HopFetch(std::string url, Check check, int redirects, size_t limit, Done done)
      : url_(std::move(url)), check_(std::move(check)), redirects_(redirects), limit_(limit), done_(std::move(done)) {}

  // The request lives until it completes.
  void Hold(CefRefPtr<CefURLRequest> request) { request_ = request; }

  void OnRequestComplete(CefRefPtr<CefURLRequest> request) override {
    request_ = nullptr;
    CefRefPtr<CefResponse> response = request->GetResponse();
    const int status = response ? response->GetStatus() : 0;
    if (status >= 300 && status < 400 && response) {
      const std::string location = response->GetHeaderByName("Location").ToString();
      const std::string next = location.empty() || redirects_ <= 0 ? std::string() : check_(location, url_);
      if (next.empty()) {
        done_(std::string(), std::string());
        return;
      }
      Hop(next, check_, redirects_ - 1, limit_, done_);
      return;
    }
    // A page cut at the limit still has its head and first text, which is what the card reads.
    const bool ok = (request->GetRequestStatus() == UR_SUCCESS || cut_) && status >= 200 && status < 300;
    if (ok && response) {
      const std::string type = response->GetMimeType().ToString();
      if (!type.empty() && type != "text/html" && type != "application/xhtml+xml") {
        done_(std::string(), std::string());
        return;
      }
    }
    done_(ok ? url_ : std::string(), ok ? body_ : std::string());
  }

  void OnDownloadData(CefRefPtr<CefURLRequest> request, const void* data, size_t length) override {
    if (cut_) return;
    const size_t room = limit_ > body_.size() ? limit_ - body_.size() : 0;
    body_.append(static_cast<const char*>(data), length < room ? length : room);
    if (length >= room) {
      cut_ = true;
      request->Cancel();
    }
  }

  void OnUploadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
  void OnDownloadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
  bool GetAuthCredentials(bool, const CefString&, int, const CefString&, const CefString&,
                          CefRefPtr<CefAuthCallback>) override {
    return false;
  }

 private:
  std::string url_;
  Check check_;
  int redirects_;
  size_t limit_;
  Done done_;
  std::string body_;
  bool cut_ = false;
  CefRefPtr<CefURLRequest> request_;

  IMPLEMENT_REFCOUNTING(HopFetch);
};

void Hop(const std::string& url, Check check, int redirects, size_t limit, Done done) {
  CefRefPtr<CefRequest> request = CefRequest::Create();
  request->SetURL(url);
  request->SetMethod("GET");
  // Fresh, without the profile's cookies or credentials, and each redirect checked here before it is followed.
  request->SetFlags(UR_FLAG_DISABLE_CACHE | UR_FLAG_STOP_ON_REDIRECT);
  CefRefPtr<HopFetch> fetch(new HopFetch(url, std::move(check), redirects, limit, std::move(done)));
  fetch->Hold(CefURLRequest::Create(request, fetch, nullptr));
}

}  // namespace

void FetchPreviewPage(const std::string& url, Check check, int redirects, size_t limit, Done done) {
  const std::string first = check(url, std::string());
  if (first.empty()) {
    done(std::string(), std::string());
    return;
  }
  Hop(first, std::move(check), redirects, limit, std::move(done));
}

}  // namespace argo
