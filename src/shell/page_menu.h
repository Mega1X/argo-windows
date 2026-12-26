// A right click on a page: ArgoCore's list (PageMenu.swift) after the engine's own items for a field, which are its
// Undo to Select All and its spelling suggestions. Each window runs the item picked.
#pragma once

#include <functional>
#include <string>

#include "core/argocore.h"
#include "include/cef_context_menu_handler.h"
#include "include/cef_menu_model.h"

namespace argo {

// Fills `model` for a click described by `params`. `is_private`: an incognito window, or one with nowhere to put a
// split or another window's page. `goes_back`: Back leads somewhere the page's own history doesn't have. `tab`: what the
// window knows of the page's tab (shown_tab, pins, pinned, favorite).
void FillPageMenu(CefRefPtr<CefBrowser> browser, CefRefPtr<CefContextMenuParams> params, CefRefPtr<CefMenuModel> model,
                  bool is_private, bool trace, bool goes_back = false, core::PageMenuPlace tab = {});

// The item's id ("linkTab", ...) for a command the menu gave, "" for one of the engine's.
std::string PageMenuItem(int command_id);

// The items that act on the page alone: true when `item` was one of them.
bool RunPageMenuItem(const std::string& item, CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                     CefRefPtr<CefContextMenuParams> params, bool trace);

// Copy Image: fetches `url` as the page has it and puts it on the clipboard; `done` (may be empty) hears how it went.
void CopyPageImage(CefRefPtr<CefBrowser> browser, const std::string& url, std::function<void(bool)> done);

}  // namespace argo
