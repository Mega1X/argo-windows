// 5-Second Previews' pieces outside the window: the preview's fetch, hop by hop (each address checked before it is
// asked for, as the Mac's LinkSummaryFetch does, without the profile's cookies or credentials), and the client of
// the card's own page.
#pragma once

#include <functional>
#include <string>

#include "include/cef_client.h"
#include "include/views/cef_browser_view.h"

namespace argo {

// Fetches `url` with at most `redirects` redirects, each hop's address first passed to `check` (which returns the
// address to ask for, or "" to stop), keeping `limit` bytes of the body. `done` gets the final address and the body,
// or empty strings when it failed.
void FetchPreviewPage(const std::string& url, std::function<std::string(const std::string& raw, const std::string& base)> check,
                      int redirects, size_t limit, std::function<void(const std::string& url, const std::string& body)> done);

// The card's page: Alloy style, opens nothing.
class CardPage : public CefBrowserViewDelegate, public CefClient, public CefLifeSpanHandler {
 public:
  cef_runtime_style_t GetBrowserRuntimeStyle() override { return CEF_RUNTIME_STYLE_ALLOY; }
  CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
  bool OnBeforePopup(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int popup_id,
                     const CefString& target_url, const CefString& target_frame_name,
                     CefLifeSpanHandler::WindowOpenDisposition target_disposition, bool user_gesture,
                     const CefPopupFeatures& popupFeatures, CefWindowInfo& windowInfo, CefRefPtr<CefClient>& client,
                     CefBrowserSettings& settings, CefRefPtr<CefDictionaryValue>& extra_info,
                     bool* no_javascript_access) override {
    return true;
  }

 private:
  IMPLEMENT_REFCOUNTING(CardPage);
};

}  // namespace argo
