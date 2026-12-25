#include "shell/boost_window.h"

#include <algorithm>
#include <utility>

#include "core/start_page.h"
#include "include/views/cef_display.h"
#include "include/wrapper/cef_helpers.h"
#include "shell/app_icon.h"

namespace argo {

namespace {

constexpr int kClose = 1;
constexpr int kKeyEscape = 0x1B;
constexpr int kWidth = 360;
constexpr int kGap = 8;
constexpr int kCenteredWidth = 720, kCenteredHeight = 580;

// The one that's open.
CefRefPtr<BoostWindow>& Shown() {
  static CefRefPtr<BoostWindow> shown;
  return shown;
}

}  // namespace

// static
void BoostWindow::Open(const std::string& title, const std::string& url, const std::string& token, const CefRect& beside,
                       Changed on_change) {
  CEF_REQUIRE_UI_THREAD();
  CloseOpen();
  CefRefPtr<BoostWindow> made = new BoostWindow(title, url, token, beside, std::move(on_change));
  Shown() = made;
  CefWindow::CreateTopLevelWindow(made);
}

// static
void BoostWindow::OpenOver(const std::string& title, const std::string& url, const std::string& token, const CefRect& over,
                           Changed on_change) {
  CEF_REQUIRE_UI_THREAD();
  CloseOpen();
  CefRefPtr<BoostWindow> made = new BoostWindow(title, url, token, over, std::move(on_change));
  made->centered_ = true;
  Shown() = made;
  CefWindow::CreateTopLevelWindow(made);
}

// static
void BoostWindow::CloseOpen() {
  if (CefRefPtr<BoostWindow> shown = Shown()) {
    Shown() = nullptr;
    shown->on_change_ = nullptr;
    if (shown->window_) shown->window_->Close();
  }
}

// static
bool BoostWindow::IsOpen() { return Shown() != nullptr; }

// static
void BoostWindow::Run(const std::string& script) {
  CefRefPtr<BoostWindow> shown = Shown();
  CefRefPtr<CefBrowser> browser = shown && shown->page_ ? shown->page_->GetBrowser() : nullptr;
  if (browser) browser->GetMainFrame()->ExecuteJavaScript(script, "", 0);
}

// static
void BoostWindow::TakeKeys() {
  CefRefPtr<BoostWindow> shown = Shown();
  if (!shown || !shown->window_ || !shown->page_) return;
  shown->window_->Activate();
  shown->page_->RequestFocus();
}

// static
void BoostWindow::StayOnTop(bool on) {
  if (CefRefPtr<BoostWindow> shown = Shown(); shown && shown->window_) shown->window_->SetAlwaysOnTop(on);
}

void BoostWindow::OnWindowCreated(CefRefPtr<CefWindow> window) {
  SetArgoIcon(window);
  window_ = window;
  window->SetTitle(title_);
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
  if (centered_) {
    const int wide = (std::min)(kCenteredWidth, area.width), high = (std::min)(kCenteredHeight, area.height);
    const CefRect over = beside_.width > 0 ? beside_ : area;
    window->SetBounds(CefRect((std::clamp)(over.x + (over.width - wide) / 2, area.x, area.x + area.width - wide),
                              (std::clamp)(over.y + (over.height - high) / 2, area.y, area.y + area.height - high), wide, high));
  } else {
    window->SetBounds(CefRect(x, y, kWidth, height));
  }
  window->Show();
  window->Activate();
  page_->RequestFocus();
}

void BoostWindow::OnWindowDestroyed(CefRefPtr<CefWindow> window) {
  page_ = nullptr;
  window_ = nullptr;
  if (Shown() && Shown().get() == this) Shown() = nullptr;
  // CloseOpen let go of it first: this is the person's own closing.
  if (Changed closed = centered_ ? std::exchange(on_change_, nullptr) : nullptr) closed("closed", std::string());
}

bool BoostWindow::OnAccelerator(CefRefPtr<CefWindow> window, int command_id) {
  if (command_id != kClose) return false;
  window->Close();
  return true;
}

void BoostWindow::OnAddressChange(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, const CefString& url) {
  if (!frame->IsMain()) return;
  const auto change = core::BoostEditorChange(url.ToString(), token_);
  if (!change || !on_change_) return;
  // The callback may close this window (Delete Boost): keep it while it runs.
  CefRefPtr<BoostWindow> keep(this);
  Changed on_change = on_change_;
  on_change(change->first, change->second);
}

}  // namespace argo
