// What the cards drawn by a page of Argo's own share: a folder's preview and Argo's menu. UI thread.
#pragma once

#include <functional>
#include <optional>
#include <string>
#include <utility>

#include "core/start_page.h"
#include "include/base/cef_callback.h"
#include "include/cef_display_handler.h"
#include "include/cef_load_handler.h"
#include "include/cef_task.h"
#include "include/wrapper/cef_closure_task.h"
#include "shell/link_preview.h"

namespace argo {

// The page of a card over the window: its changes come as its own fragment.
class ChangingCard : public CardPage, public CefDisplayHandler, public CefLoadHandler {
 public:
  using Changed = std::function<void(const std::string& key, const std::string& value)>;
  // `loaded` runs once the page is there: only then can it keep the keys.
  ChangingCard(std::string token, Changed changed, std::function<void()> loaded)
      : token_(std::move(token)), changed_(std::move(changed)), loaded_(std::move(loaded)) {}

  CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
  CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }
  void OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int http_status_code) override {
    if (frame->IsMain()) CefPostTask(TID_UI, base::BindOnce([](std::function<void()> loaded) { loaded(); }, loaded_));
  }
  void OnAddressChange(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, const CefString& url) override {
    if (!frame->IsMain()) return;
    const auto change = core::BoostEditorChange(url.ToString(), token_);
    // Outside the engine's call: a change may close the card.
    if (change) CefPostTask(TID_UI, base::BindOnce([](Changed changed, std::string key, std::string value) { changed(key, value); },
                                                   changed_, change->first, change->second));
  }

 private:
  std::string token_;
  Changed changed_;
  std::function<void()> loaded_;
  IMPLEMENT_REFCOUNTING(ChangingCard);
};

}  // namespace argo
