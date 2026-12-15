#include "shell/ask_window.h"

#include <algorithm>

#include "core/start_page.h"
#include "include/views/cef_display.h"
#include "include/wrapper/cef_helpers.h"
#include "shell/app_icon.h"

namespace argo {

namespace {

constexpr int kClose = 1;
constexpr int kKeyEscape = 0x1B;
constexpr int kWidth = 400;
constexpr int kGap = 8;

// The one that's open.
CefRefPtr<AskWindow>& Shown() {
  static CefRefPtr<AskWindow> shown;
  return shown;
}

}  // namespace

// static
void AskWindow::Open(const std::string& url, const std::string& token, const CefRect& beside, Changed on_change) {
  CEF_REQUIRE_UI_THREAD();
  CloseOpen();
  CefRefPtr<AskWindow> made = new AskWindow(url, token, beside, std::move(on_change));
  Shown() = made;
  CefWindow::CreateTopLevelWindow(made);
}

// static
void AskWindow::CloseOpen() {
  if (CefRefPtr<AskWindow> shown = Shown()) {
    Shown() = nullptr;
    shown->on_change_ = nullptr;
    if (shown->window_) shown->window_->Close();
  }
}

// static
bool AskWindow::IsOpen() { return Shown() != nullptr; }

// static
void AskWindow::Run(const std::string& script) {
  CefRefPtr<AskWindow> shown = Shown();
  if (!shown || !shown->page_) return;
  if (CefRefPtr<CefBrowser> browser = shown->page_->GetBrowser()) {
    browser->GetMainFrame()->ExecuteJavaScript(script, browser->GetMainFrame()->GetURL(), 0);
  }
}

void AskWindow::OnWindowCreated(CefRefPtr<CefWindow> window) {
  SetArgoIcon(window);
  window_ = window;
  window->SetTitle("Ask About This Page");
  CefBrowserSettings settings;
  page_ = CefBrowserView::CreateBrowserView(this, url_, settings, nullptr, nullptr, this);
  window->AddChildView(page_);
  window->SetAccelerator(kClose, kKeyEscape, false, false, false, false);
  // Beside the browser window, on its right where the screen has room, else over its right edge.
  CefRefPtr<CefDisplay> display = CefDisplay::GetDisplayMatchingBounds(beside_, false);
  const CefRect area = display ? display->GetWorkArea() : CefRect(0, 0, 1920, 1080);
  const int height = (std::min)(beside_.height > 0 ? beside_.height : 760, area.height);
  int x = beside_.x + beside_.width + kGap;
  if (x + kWidth > area.x + area.width) x = area.x + area.width - kWidth - kGap;
  const int y = (std::max)(area.y, (std::min)(beside_.y, area.y + area.height - height));
  window->SetBounds(CefRect(x, y, kWidth, height));
  window->Show();
  window->Activate();
  page_->RequestFocus();
}

void AskWindow::OnWindowDestroyed(CefRefPtr<CefWindow> window) {
  page_ = nullptr;
  window_ = nullptr;
  if (Shown() && Shown().get() == this) Shown() = nullptr;
}

bool AskWindow::OnAccelerator(CefRefPtr<CefWindow> window, int command_id) {
  if (command_id != kClose) return false;
  window->Close();
  return true;
}

void AskWindow::OnAddressChange(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, const CefString& url) {
  if (!frame->IsMain()) return;
  const auto change = core::AskPageRequest(url.ToString(), token_);
  if (!change || !on_change_) return;
  // Keep this window while the callback runs.
  CefRefPtr<AskWindow> keep(this);
  Changed on_change = on_change_;
  on_change(change->first, change->second);
}

}  // namespace argo
