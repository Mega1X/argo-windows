// Argo's menu, under the ⋯ button at the sidebar's top and on Alt+F. What it holds is src/core/app_menu.cc's; every row
// runs the bar's command of its name.
#include <string>
#include <utility>

#include "core/app_menu.h"
#include "include/base/cef_callback.h"
#include "include/base/cef_logging.h"
#include "include/cef_task.h"
#include "include/wrapper/cef_closure_task.h"
#include "shell/browser_window.h"
#include "shell/shortcuts.h"
#include "shell/updates.h"

namespace argo {
namespace {

constexpr int kAppMenuCommand = 6000;  // the menu's commands, one for each row

}  // namespace

void BrowserWindow::ShowAppMenu() {
  if (!window_ || window_closing_) return;
  const Tab* tab = ShownTab();
  CefRefPtr<CefBrowser> browser = ShownBrowser();
  core::AppMenuState state;
  state.page = tab && !tab->url.empty() && !core::IsBuiltInPage(tab->url);
  state.incognito = incognito_;
  state.own_space = own_space_;
  state.full_screen = window_->IsFullscreen();
  if (browser) state.zoom = core::ZoomPercent(browser->GetHost()->GetZoomLevel());
  state.update = CurrentUpdate().ready;
  app_menu_ = core::AppMenu(state);

  CefRefPtr<CefMenuModel> model = CefMenuModel::CreateMenuModel(this);
  CefRefPtr<CefMenuModel> into = model;
  for (size_t i = 0; i < app_menu_.size(); ++i) {
    const core::AppMenuRow& row = app_menu_[i];
    const int command = kAppMenuCommand + static_cast<int>(i);
    if (row.id == "-") {
      into->AddSeparator();
    } else if (row.id == ">") {
      into = model->AddSubMenu(command, row.title);
    } else if (row.id == "<") {
      into = model;
    } else {
      into->AddItem(command, row.title);
      into->SetEnabled(command, row.enabled);
      // Its keys as they are now, changed ones too; the first when it has several.
      const std::string& action = row.keys.empty() ? row.id : row.keys;
      for (const Shortcut& shortcut : Shortcuts()) {
        if (shortcut.id != action) continue;
        into->SetAccelerator(command, shortcut.key, shortcut.shift, shortcut.ctrl, shortcut.alt);
        break;
      }
    }
  }
  if (checking_) LOG(WARNING) << "check: argo menu, " << app_menu_.size() << " rows";
  // With the sidebar hidden the button is too: the window's corner on the sidebar's side.
  const bool right = core::SidebarOnRight();
  CefRect at = window_->GetClientAreaBoundsInScreen();
  at.height = 0;
  if (menu_ && sidebar_ && sidebar_->IsVisible()) at = menu_->GetBoundsInScreen();
  window_->ShowMenu(model, CefPoint(right ? at.x + at.width : at.x, at.y + at.height),
                    right ? CEF_MENU_ANCHOR_TOPRIGHT : CEF_MENU_ANCHOR_TOPLEFT);
}

bool BrowserWindow::AppMenuPicked(int command) {
  if (command < kAppMenuCommand || command >= kAppMenuCommand + static_cast<int>(app_menu_.size())) return false;
  // Once the menu has gone: a row may close the window it opened over.
  CefPostTask(TID_UI, base::BindOnce(&BrowserWindow::RunCommand, CefRefPtr<BrowserWindow>(this),
                                     app_menu_[static_cast<size_t>(command - kAppMenuCommand)].id));
  return true;
}

}  // namespace argo
