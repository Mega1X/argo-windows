// The sidebar with the mouse: right-click menus on its rows, picking several tabs, dragging tabs and folders to another place, and dragging its
// edge to make it wider. What a menu holds, where a drag lands and how wide the sidebar gets is ArgoCore's
// (SidebarMouse.swift, with the Mac's SidebarResize); the presses come from the hook in pointer_press.
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <functional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "core/start_page.h"
#include "include/base/cef_callback.h"
#include "include/cef_parser.h"
#include "include/cef_task.h"
#include "include/views/cef_fill_layout.h"
#include "include/wrapper/cef_closure_task.h"
#include "include/wrapper/cef_helpers.h"
#include "shell/agent_pill.h"
#include "shell/browser_window.h"
#include "shell/clipboard.h"
#include "shell/overlay_paint.h"
#include "shell/pointer_press.h"
#include "shell/row_paint.h"

#define CHECK_TRACE(msg)                             \
  do {                                               \
    if (checking_) LOG(WARNING) << "check: " << msg; \
  } while (false)

namespace argo {
namespace {

constexpr int kSidebarCommand = 3000;  // the menus' commands, one for each row
constexpr char kToolbarKey[] = "b";     // the toolbar's menu, whose rows are commands as the space's are
constexpr int kDragStart = 6;          // the pointer goes this far before a press is a drag
constexpr int kEdgeInside = 4, kEdgeOutside = 2;
constexpr int kLineHeight = 2;
constexpr int kDefaultWidth = 272;    // on the 4 pt grid
constexpr int kSnapWidth = 228;       // SidebarResize.doubleClickWidth
constexpr std::chrono::milliseconds kTwoClicks{500};
constexpr cef_color_t kAegean = 0xFF1F4E79;

bool Holds(const CefRect& rect, const CefPoint& at) {
  return at.x >= rect.x && at.x < rect.x + rect.width && at.y >= rect.y && at.y < rect.y + rect.height;
}

// A menu reads "&" as the letter to press for a row; twice is the character.
std::string MenuTitle(const std::string& title) {
  std::string out;
  for (const char c : title) out += c == '&' ? std::string("&&") : std::string(1, c);
  return out;
}

}  // namespace

// static
int BrowserWindow::sidebar_width_ = 0;

// static
int BrowserWindow::SidebarWide() {
  if (!sidebar_width_) {
    const int kept = core::KeptSidebarWidth();
    sidebar_width_ = kept ? kept : kDefaultWidth;
  }
  return sidebar_width_;
}

// static
std::optional<std::map<std::string, core::FolderIcon>> BrowserWindow::folder_icons_;

// static
const std::map<std::string, core::FolderIcon>& BrowserWindow::KeptFolderIcons() {
  if (!folder_icons_) folder_icons_ = core::FolderIcons();
  return *folder_icons_;
}

// ---- The rows ------------------------------------------------------------------

std::vector<core::SidebarRowPlace> BrowserWindow::SidebarRows() {
  std::vector<core::SidebarRowPlace> rows;
  if (!tab_list_) return rows;
  const auto depth_of = [this](std::string parent) {
    int depth = 0;
    for (const Folder* up = FindFolder(parent); up && depth < 64; up = FindFolder(up->parent)) ++depth;
    return depth;
  };
  const auto tab_key = [](int id) { return "t" + std::to_string(id); };
  for (size_t i = 0; i < tab_list_->GetChildViewCount(); ++i) {
    CefRefPtr<CefView> view = tab_list_->GetChildViewAt(static_cast<int>(i));
    if (!view || !view->IsVisible()) continue;
    core::SidebarRowPlace row;
    const CefRect bounds = view->GetBoundsInScreen();
    row.top = bounds.y;
    row.height = bounds.height;
    if (tab_divider_ && view->IsSame(tab_divider_)) {
      row.key = "d";
      row.kind = 'd';
    }
    for (const Tab& tab : tabs_) {
      if (!row.key.empty()) break;
      if (!view->IsSame(tab.row)) continue;
      const Folder* folder = FindFolder(tab.parent);
      row.key = tab_key(tab.id);
      row.kind = tab.split ? 'p' : folder && folder->live ? 'x' : 't';
      row.section = tab.section;
      row.parent = tab.parent;
      row.group = tab.group ? std::to_string(tab.group) : std::string();
      row.depth = tab.split || tab.group ? 1 : depth_of(tab.parent);
    }
    for (const Folder& folder : folders_) {
      if (!row.key.empty()) break;
      if (!view->IsSame(folder.row)) continue;
      row.key = "f" + folder.id;
      row.kind = folder.live ? 'l' : 'f';
      row.section = folder.section;
      row.parent = folder.parent;
      row.open = folder.open;
      row.depth = depth_of(folder.parent);
    }
    for (const TodayGroup& group : groups_) {
      if (!row.key.empty()) break;
      if (!view->IsSame(group.row)) continue;
      row.key = "g" + std::to_string(group.id);
      row.kind = 'g';
      row.section = "today";
      row.open = group.open;
      const auto first = std::find_if(tabs_.begin(), tabs_.end(), [&](const Tab& t) { return t.group == group.id; });
      if (first != tabs_.end()) row.parent = tab_key(first->id);
    }
    for (const SplitView& split : splits_) {
      if (!row.key.empty()) break;
      if (!view->IsSame(split.row)) continue;
      row.key = "s" + std::to_string(split.id);
      row.kind = 's';
      row.section = "today";
      const std::vector<int> panes = PanesOf(split.id);
      if (!panes.empty()) row.parent = tab_key(panes.front());
    }
    if (!row.key.empty()) rows.push_back(std::move(row));
  }
  return rows;
}

bool BrowserWindow::UnderOverlay(const CefPoint& at) {
  if (!window_) return false;
  // Not the floating toolbar and a Peek's veil, which lie along the sidebar as the page does, nor a drag's own line.
  std::vector<CefRefPtr<CefOverlayController>> over = {app_menu_.overlay, folder_preview_.overlay, preview_overlay_,
                                                       bar_overlay_,      find_overlay_,           full_screen_hint_.overlay(),
                                                       tab_toast_.overlay(), AgentPill::Overlay(window_)};
  if (switcher_) over.push_back(switcher_->overlay);
  if (speak_) over.push_back(speak_->overlay);
  if (lens_) over.push_back(lens_->overlay);
  for (const Peek& peek : peeks_) {
    over.push_back(peek.overlay);
    over.push_back(peek.bar_overlay);
  }
  const CefRect window = window_->GetClientAreaBoundsInScreen();
  const CefPoint inside(at.x - window.x, at.y - window.y);
  return std::any_of(over.begin(), over.end(), [&](const CefRefPtr<CefOverlayController>& overlay) {
    return overlay && overlay->IsValid() && overlay->IsVisible() && Holds(overlay->GetBounds(), inside);
  });
}

bool BrowserWindow::OverSidebar(const CefPoint& at) {
  // A window over this one, and the panels that open in the sidebar, keep their own clicks.
  return window_ && sidebar_ && tab_scroll_ && sidebar_->IsVisible() && tab_scroll_->IsVisible() && !window_closing_ && !(bar_ && bar_->IsVisible()) &&
         PointerIn(window_->GetWindowHandle()) && Holds(sidebar_->GetBoundsInScreen(), at) && !UnderOverlay(at);
}

// ---- The menus -----------------------------------------------------------------

bool BrowserWindow::SidebarRightPress(const CefPoint& at) {
  PressBesideFolderPreview(at);
  PressBesideAppMenu(at);
  if (OverToolbar(at)) {
    AfterRightRelease([self = CefRefPtr<BrowserWindow>(this), at] { self->ShowSidebarMenu(kToolbarKey, at); });
    return true;
  }
  if (!OverSidebar(at)) return false;
  std::string key;
  if (Holds(tab_clip_->GetBoundsInScreen(), at)) {
    for (const core::SidebarRowPlace& row : SidebarRows()) {
      if (at.y >= row.top && at.y < row.top + row.height && row.kind != 'd') key = row.key;
    }
  } else if (!(space_label_ && space_label_->IsVisible() && Holds(space_label_->GetBoundsInScreen(), at))) {
    return false;
  }
  // As menus open in Windows, and outside the hook, which a menu would hold up.
  AfterRightRelease([self = CefRefPtr<BrowserWindow>(this), key, at] { self->ShowSidebarMenu(key, at); });
  return true;
}

void BrowserWindow::ShowSidebarMenu(const std::string& key, const CefPoint& at) {
  if (!window_ || window_closing_) return;
  CefRefPtr<CefDictionaryValue> place = CefDictionaryValue::Create();
  std::string kind = "space";
  const char what = key.empty() ? ' ' : key[0];
  const Tab* tab = what == 't' || what == 'p' ? FindTab(std::atoi(key.c_str() + 1)) : nullptr;
  // On one of several picked tabs, the menu is all of theirs.
  const std::vector<int> picked = Picked();
  const bool several = tab && what == 't' && picked.size() > 1 && picks_.count(tab->id);
  if (several) {
    kind = "picked";
    place->SetInt("count", static_cast<int>(picked.size()));
    place->SetInt("panes", core::SplitPaneLimit());
    const auto each = [&](const std::function<bool(const Tab&)>& is) {
      return std::count_if(picked.begin(), picked.end(), [&](int id) { return is(*FindTab(id)); });
    };
    place->SetBool("web", each([](const Tab& t) { return t.url.rfind("http", 0) == 0; }) > 0);
    place->SetBool("muted", each([](const Tab& t) { return !t.muted; }) == 0);
    place->SetBool("inSplit", each([](const Tab& t) { return t.split != 0; }) > 0);
    place->SetBool("pins", each([this](const Tab& t) { return CanPin(t); }) > 0);
    place->SetBool("pinned", each([this](const Tab& t) { return CanPin(t) && t.section != "pinned"; }) == 0);
  } else if (tab && what == 'p') {
    kind = "previewed";
    place->SetBool("web", tab->url.rfind("http", 0) == 0);
  } else if (tab) {
    kind = tab->split ? "pane" : tab->section == "today" ? "tab" : tab->section;
    place->SetBool("web", tab->url.rfind("http", 0) == 0);
    place->SetBool("open", tab->id == shown_);
    place->SetBool("muted", tab->muted);
    place->SetBool("named", !tab->name.empty());
    place->SetBool("customIcon", !tab->own_icon.empty());
    place->SetBool("pins", CanPin(*tab));
    place->SetString("folder", tab->parent);
    const Folder* folder = FindFolder(tab->parent);
    if (tab->section != "today" && !own_space_ && !(folder && folder->live)) {
      const std::optional<core::PinnedHomePage> home = core::PinnedHome(tab->saved_id);
      place->SetBool("home", home.has_value());
      place->SetBool("away", home && home->url != tab->url);
    }
    bool passed = false;
    for (const Tab& other : tabs_) {
      if (other.id == tab->id) passed = true;
      if (other.id == tab->id || other.section != "today") continue;
      place->SetBool("others", true);
      if (passed) place->SetBool("below", true);
    }
  } else if (what == 'f') {
    const Folder* folder = FindFolder(key.substr(1));
    if (!folder) return;
    kind = folder->live ? "live" : "folder";
    if (const auto icon = KeptFolderIcons().find(folder->id); icon != KeptFolderIcons().end()) place->SetString("icon", icon->second.symbol);
  } else if (what == 'g') {
    kind = "group";
  } else if (what == 's') {
    const SplitView* split = FindSplit(std::atoi(key.c_str() + 1));
    if (!split) return;
    kind = "split";
    place->SetBool("vertical", split->vertical);
    place->SetBool("open", ShownTab() && ShownTab()->split == split->id);
  } else if (what == ' ') {
    place->SetBool("others", std::any_of(tabs_.begin(), tabs_.end(), [](const Tab& t) { return t.section == "today"; }));
    place->SetBool("pinned", std::any_of(order_.begin(), order_.end(), [this](const std::string& entry) { return EntrySection(entry) == "pinned"; }));
    place->SetBool("collapsed", CollapsedPinned().count(space_) > 0);
    place->SetBool("toolbar", toolbar_on_);
    for (const core::SpaceInfo& space : spaces_) {
      if (space.id == space_) place->SetString("engine", space.engine);
    }
  } else if (key == kToolbarKey) {
    kind = "toolbar";
    const Tab* page = ShownTab();
    place->SetBool("web", page && page->url.rfind("http", 0) == 0);
    place->SetBool("open", toolbar_on_);
    place->SetBool("hides", toolbar_hides_);
    place->SetBool("inSplit", page && page->split != 0);
    place->SetBool("field", OverAddress(at));
    place->SetBool("selected", address_->HasFocus() && address_->HasSelection());
  } else {
    return;  // its tab went meanwhile
  }
  place->SetString("kind", kind);
  place->SetBool("isPrivate", own_space_);
  place->SetString("space", space_);
  CefRefPtr<CefListValue> spaces = CefListValue::Create();
  for (size_t i = 0; i < spaces_.size(); ++i) {
    CefRefPtr<CefListValue> space = CefListValue::Create();
    space->SetString(0, spaces_[i].id);
    space->SetString(1, spaces_[i].title);
    spaces->SetList(i, space);
  }
  place->SetList("spaces", spaces);
  CefRefPtr<CefListValue> folders = CefListValue::Create();
  for (const std::string& entry : order_) {
    const Folder* folder = entry[0] == 'f' ? FindFolder(entry.substr(1)) : nullptr;
    if (!folder || folder->live || folder->section != "pinned") continue;
    CefRefPtr<CefListValue> listed = CefListValue::Create();
    listed->SetString(0, folder->id);
    listed->SetString(1, folder->name);
    folders->SetList(folders->GetSize(), listed);
  }
  place->SetList("folders", folders);
  CefRefPtr<CefValue> value = CefValue::Create();
  value->SetDictionary(place);
  sidebar_menu_ = core::SidebarMenuRows(CefWriteJSON(value, JSON_WRITER_DEFAULT).ToString());
  if (sidebar_menu_.empty()) return;
  sidebar_menu_key_ = several ? "m" : key == kToolbarKey ? std::string() : key;
  CefRefPtr<CefMenuModel> model = CefMenuModel::CreateMenuModel(this);
  CefRefPtr<CefMenuModel> into = model;
  for (size_t i = 0; i < sidebar_menu_.size(); ++i) {
    const core::SidebarMenuRow& row = sidebar_menu_[i];
    const int command = kSidebarCommand + static_cast<int>(i);
    if (row.id == "-") {
      into->AddSeparator();
    } else if (row.id == ">") {
      into = model->AddSubMenu(command, row.title);
    } else if (row.id == "<") {
      into = model;
    } else if (row.checked) {
      into->AddCheckItem(command, MenuTitle(row.title));
      into->SetChecked(command, true);
    } else {
      into->AddItem(command, MenuTitle(row.title));
      into->SetEnabled(command, row.enabled);
    }
  }
  CHECK_TRACE("sidebar menu: " << kind << ", " << sidebar_menu_.size() << " rows");
  window_->ShowMenu(model, at, CEF_MENU_ANCHOR_TOPLEFT);
}

bool BrowserWindow::SidebarMenuPicked(int command) {
  if (command < kSidebarCommand || command >= kSidebarCommand + static_cast<int>(sidebar_menu_.size())) return false;
  // Once the menu has gone: a row may close what it was opened on.
  CefPostTask(TID_UI, base::BindOnce(&BrowserWindow::RunSidebarItem, CefRefPtr<BrowserWindow>(this),
                                     sidebar_menu_[static_cast<size_t>(command - kSidebarCommand)].id, sidebar_menu_key_));
  return true;
}

void BrowserWindow::RunSidebarItem(const std::string& item, const std::string& key) {
  if (!window_ || window_closing_) return;
  CHECK_TRACE("sidebar menu picked " << item);
  if (key.empty()) {
    if (item == "newTab") NewTab(std::string());
    else if (item == "fieldCut") EditAddress(CEF_TFC_CUT);
    else if (item == "fieldCopy") EditAddress(CEF_TFC_COPY);
    else if (item == "fieldPaste") EditAddress(CEF_TFC_PASTE);
    else RunCommand(item);
    return;
  }
  if (key[0] == 'm') {
    RunPicked(item);
    return;
  }
  if (key[0] == 'f') {
    Folder* folder = FindFolder(key.substr(1));
    if (!folder) return;
    const std::string id = folder->id;
    if (item == "rename") {
      OpenFolderEditor(id);
    } else if (item.rfind("folderIcon:", 0) == 0) {
      SaveTabs();  // a new folder is in the file by then
      const bool kept = core::SetFolderIcon(id, item.substr(11));
      folder_icons_.reset();
      RefreshFolderRow(*FindFolder(id));
      CHECK_TRACE("folder icon " << (kept ? "" : "not ") << "kept: " << item.substr(11));
    } else if (item == "newFolderInside") {
      const std::string made = AddFolder(std::string(), "Untitled", folder->section, id);
      SetFolderOpen(*FindFolder(id), true);
      SetFolderOpen(*FindFolder(made), true);
      RebuildTabRows();
      Relayout();
      SaveTabs();
      OpenFolderEditor(made);
    } else if (item == "deleteFolder") {
      DeleteFolder(id);
    } else if (item == "liveOpen") {
      OpenLiveFolder(id);
    } else if (item == "liveRefresh") {
      RefreshLiveFolder(id);
    }
    return;
  }
  const int id = std::atoi(key.c_str() + 1);
  if (key[0] == 'g') {
    // Remove header: its tabs stay, loose.
    for (Tab& tab : tabs_) {
      if (tab.group == id) tab.group = 0;
    }
    RebuildTabRows();
    Relayout();
    SaveTabs();
    return;
  }
  if (key[0] == 's') {
    SplitView* split = FindSplit(id);
    if (!split) return;
    const std::vector<int> panes = PanesOf(id);
    if (item == "separateAll") {
      for (const int pane : panes) FindTab(pane)->split = 0;
      DissolveLoneSplits();
      RebuildTabRows();
      if (shown_) ShowTab(shown_);
      Relayout();
      SaveTabs();
    } else if (item == "flip") {
      split->vertical = !split->vertical;
      RefreshSplitRow(*split);
      LayoutContent();
      SaveTabs();
    } else if (item == "copySplit") {
      RunCommand("copySplitReferences");
    } else if (item == "archive") {
      ArchiveTabs(panes);
    }
    return;
  }
  Tab* tab = FindTab(id);
  if (!tab) return;
  if (key[0] == 'p' && item != "copyLink") {
    RunPreviewedItem(item, id);
    return;
  }
  if (item == "copyLink") {
    CopyToClipboard(core::CleanUrl(tab->url));
  } else if (item == "copyMarkdown") {
    CopyToClipboard(core::MarkdownLink(tab->name, tab->title, tab->url));
  } else if (item == "pin") {
    MoveToSection(id, tab->section == "pinned" ? "today" : "pinned");
  } else if (item == "favorite") {
    MoveToSection(id, tab->section == "favorite" ? "today" : "favorite");
  } else if (item == "reset") {
    ResetPinnedTab(id);
  } else if (item.rfind("toFolder:", 0) == 0) {
    if (const Folder* folder = FindFolder(item.substr(9))) MoveToSection(id, folder->section, folder->id);
  } else if (item == "toNewFolder") {
    const std::string folder = AddFolder(std::string(), "New Folder", "pinned", std::string());
    MoveToSection(id, "pinned", folder);
    CHECK_TRACE("new folder with the tab");
    OpenFolderEditor(folder);
  } else if (item == "expandPane") {
    RunCommand("expandSplitPane");
  } else if (item == "changeIcon") {
    OpenTabIconEditor(id);
  } else if (item == "siteIcon") {
    SetTabIcon(*tab, std::string());
  } else if (item == "rename") {
    OpenTabEditor(id);
  } else if (item == "pageTitle") {
    tab->name.clear();
    RefreshTabRow(*tab);
    SaveTabs();
  } else if (item == "mute") {
    SetMuted(*tab, !tab->muted);
  } else if (item == "customize") {
    RunCommand("newBoost");
  } else if (item == "addSplit") {
    AddSplitView();
  } else if (item == "duplicate") {
    DuplicateTab(id);
  } else if (item.rfind("moveTo:", 0) == 0) {
    MoveTab(id, item.substr(7));
  } else if (item == "moveToNew") {
    MoveToNewSpace({id});
  } else if (item == "editPinnedURL") {
    OpenPinnedPageEditor(id);
  } else if (item == "replacePinnedURL") {
    ReplacePinnedPage(id);
  } else if (item == "separate") {
    SeparateFromSplit(id, id == shown_);
  } else if (item == "archive") {
    if (tab->section == "today") CloseTab(id);
    else ArchiveTabs({id});
  } else if (item == "archiveOthers" || item == "archiveBelow") {
    std::vector<int> going;
    bool passed = item == "archiveOthers";
    for (const Tab& other : tabs_) {
      if (other.id == id) passed = true;
      else if (passed && other.section == "today") going.push_back(other.id);
    }
    ArchiveTabs(going);
  }
}

void BrowserWindow::ShowBesides(const std::vector<int>& ids) {
  const auto going = [&](int id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); };
  if (!going(shown_)) return;
  // Another tab comes first, so none of the ones going is shown on the way out.
  const auto stays = std::find_if(tabs_.begin(), tabs_.end(), [&](const Tab& t) { return !going(t.id) && IsOpen(t); });
  if (stays != tabs_.end()) ShowTab(stays->id);
  else NewTab(std::string());
}

void BrowserWindow::ArchiveTabs(const std::vector<int>& ids) {
  ShowBesides(ids);
  for (const int id : ids) {
    Tab* tab = FindTab(id);
    if (!tab) continue;
    // A pinned tab or favorite leaves its place first: closed there, it would only lose its page.
    tab->section = "today";
    tab->parent.clear();
    std::erase(order_, "t" + std::to_string(id));
    CloseTab(id);
  }
  SortTabs();
  RebuildTabRows();
  Relayout();
  SaveTabs();
  CHECK_TRACE("archived " << ids.size() << " tabs");
}

void BrowserWindow::DeleteFolder(const std::string& id) {
  std::vector<int> tabs;
  std::vector<std::string> gone = {id};
  for (const Tab& tab : tabs_) {
    if (tab.section != "today" && Within("t" + std::to_string(tab.id), id)) tabs.push_back(tab.id);
  }
  for (const Folder& folder : folders_) {
    if (Within("f" + folder.id, id)) gone.push_back(folder.id);
  }
  ArchiveTabs(tabs);
  for (const std::string& folder : gone) {
    std::erase(order_, "f" + folder);
    expanded_.erase(folder);
  }
  std::erase_if(folders_, [&](const Folder& f) { return std::find(gone.begin(), gone.end(), f.id) != gone.end(); });
  core::SaveExpandedFolders(expanded_);
  RebuildTabRows();
  Relayout();
  SaveTabs();
  CHECK_TRACE("deleted a folder with " << tabs.size() << " tabs");
}

// ---- Several tabs at once ---------------------------------------------------------

std::vector<int> BrowserWindow::Picked() {
  std::vector<int> picked;
  for (const std::string& key : order_) {
    if (key[0] == 't' && picks_.count(std::atoi(key.c_str() + 1))) picked.push_back(std::atoi(key.c_str() + 1));
  }
  for (const Tab& tab : tabs_) {
    if (tab.section == "today" && picks_.count(tab.id)) picked.push_back(tab.id);
  }
  std::erase_if(picked, [this](int id) { return !FindTab(id); });
  return picked;
}

bool BrowserWindow::PickRow(int id, bool range) {
  std::vector<int> rows;
  // A live folder's tabs are its service's: they aren't picked.
  for (const core::SidebarRowPlace& row : SidebarRows()) {
    if (row.kind == 't' || row.kind == 'p') rows.push_back(std::atoi(row.key.c_str() + 1));
  }
  if (!core::ArgoCoreLoaded() || std::find(rows.begin(), rows.end(), id) == rows.end()) return false;
  const std::vector<int> picked = core::PickTab(id, range, rows, Picked(), shown_, pick_anchor_);
  picks_ = std::set<int>(picked.begin(), picked.end());
  if (!range) pick_anchor_ = id;
  for (const Tab& tab : tabs_) RefreshTabRow(tab);
  CHECK_TRACE("picked " << picked.size() << " tabs");
  return true;
}

void BrowserWindow::ClearPicks(int anchor) {
  pick_anchor_ = anchor;
  if (picks_.empty()) return;
  picks_.clear();
  for (const Tab& tab : tabs_) RefreshTabRow(tab);
}

bool BrowserWindow::ClosePicked() {
  std::vector<int> ids = Picked();
  if (ids.size() < 2) return false;
  ClearPicks();
  if (std::any_of(ids.begin(), ids.end(), [this](int id) { return FindTab(id)->section == "today"; })) {
    ArchiveTabs(ids);
    return true;
  }
  ShowBesides(ids);
  for (const int id : ids) CloseTab(id);
  return true;
}

void BrowserWindow::MoveToNewSpace(const std::vector<int>& ids) {
  const std::string space = core::AddSpace();
  if (space.empty()) return;
  SpacesChanged();
  std::vector<std::string> left;
  for (const int id : ids) {
    const Tab* tab = FindTab(id);
    const std::string saved = tab ? tab->saved_id : std::string();
    if (MoveTab(id, space)) left.push_back(saved);
  }
  SwitchSpace(space);
  // Their pages may still have been closing as this space was saved.
  std::erase(left, std::string());
  core::RemoveFromSidebar(left);
  OpenSpaceEditor();
}

void BrowserWindow::RunPicked(const std::string& item) {
  const std::vector<int> ids = Picked();
  if (ids.empty()) return;
  if (item == "copyLinks") {
    std::string links;
    int count = 0;
    for (const int id : ids) {
      const std::string& url = FindTab(id)->url;
      if (url.empty() || core::IsBuiltInPage(url)) continue;
      links += (links.empty() ? "" : "\n") + core::CleanUrl(url);
      ++count;
    }
    if (links.empty()) return;
    const bool copied = CopyToClipboard(links);
    CHECK_TRACE("copied " << count << " links" << (copied ? "" : ", the clipboard refused"));
    if (copied) ShowNotice("Copied item links");
  } else if (item == "mute") {
    const bool mute = std::any_of(ids.begin(), ids.end(), [this](int id) { return !FindTab(id)->muted; });
    for (const int id : ids) SetMuted(*FindTab(id), mute);
  } else if (item == "openInSplitView") {
    ClearPicks();
    SplitTabs(ids);
  } else if (item == "duplicate") {
    for (const int id : ids) DuplicateTab(id);
  } else if (item.rfind("moveTo:", 0) == 0) {
    const std::string space = item.substr(7);
    if (space == space_) return;
    ClearPicks();
    ShowBesides(ids);
    for (const int id : ids) MoveTab(id, space);
  } else if (item == "moveToNew") {
    ClearPicks();
    ShowBesides(ids);
    MoveToNewSpace(ids);
  } else if (item == "pin") {
    // Any left to pin are pinned; with all of them pinned, they go back to Today.
    std::vector<int> kept;
    for (const int id : ids) {
      if (CanPin(*FindTab(id))) kept.push_back(id);
    }
    const bool pinning = std::any_of(kept.begin(), kept.end(), [this](int id) { return FindTab(id)->section != "pinned"; });
    ClearPicks();
    // Today takes each first, so from the last they keep their order.
    if (!pinning) std::reverse(kept.begin(), kept.end());
    for (const int id : kept) {
      if (!pinning || FindTab(id)->section != "pinned") MoveToSection(id, pinning ? "pinned" : "today");
    }
    CHECK_TRACE((pinning ? "pinned " : "unpinned ") << kept.size() << " picked tabs");
  } else if (item == "newFolder") {
    if (own_space_) return;
    ClearPicks();
    const std::string folder = AddFolder(std::string(), "New Folder", "pinned", std::string());
    // Above the other pinned tabs, as on the Mac.
    std::erase(order_, "f" + folder);
    order_.insert(std::find_if(order_.begin(), order_.end(), [this](const std::string& key) { return EntrySection(key) == "pinned"; }),
                  "f" + folder);
    for (const int id : ids) MoveToSection(id, "pinned", folder);
    CHECK_TRACE("new folder with " << ids.size() << " tabs");
    OpenFolderEditor(folder);
  } else if (item == "archive") {
    ClearPicks();
    ArchiveTabs(ids);
  }
}

// ---- Dragging a row --------------------------------------------------------------

void BrowserWindow::SortTabs() {
  // Favorites and pinned tabs in the sidebar's order, then Today in its own.
  const auto place = [this](const Tab& tab) {
    if (tab.section == "today") return order_.size() + 1;
    const auto at = std::find(order_.begin(), order_.end(), "t" + std::to_string(tab.id));
    return static_cast<size_t>(at - order_.begin());
  };
  std::stable_sort(tabs_.begin(), tabs_.end(), [&](const Tab& a, const Tab& b) { return place(a) < place(b); });
}

void BrowserWindow::DropRow(const std::string& key, const core::SidebarLanding& landing) {
  const std::string end = landing.before;
  if (key[0] == 'f') {
    Folder* folder = FindFolder(key.substr(1));
    if (!folder || landing.section == "today" || landing.folder == folder->id || Within("f" + landing.folder, folder->id)) return;
    // What it holds comes along, in its order.
    std::vector<std::string> block = {key};
    for (const std::string& entry : order_) {
      if (entry != key && Within(entry, folder->id)) block.push_back(entry);
    }
    folder->section = landing.section;
    folder->parent = landing.folder;
    for (const std::string& entry : block) {
      if (entry[0] == 't') FindTab(std::atoi(entry.c_str() + 1))->section = landing.section;
      else FindFolder(entry.substr(1))->section = landing.section;
      std::erase(order_, entry);
    }
    PlaceEntry(key, landing.section, landing.folder);
    const auto before = std::find(order_.begin(), order_.end(), end);
    if (!end.empty() && before != order_.end()) {
      std::erase(order_, key);
      order_.insert(std::find(order_.begin(), order_.end(), end), key);
    }
    order_.insert(std::find(order_.begin(), order_.end(), key) + 1, block.begin() + 1, block.end());
  } else {
    const int id = std::atoi(key.c_str() + 1);
    if (!FindTab(id)) return;
    MoveToSection(id, landing.section, landing.folder);
    Tab* tab = FindTab(id);
    if (!tab || tab->section != landing.section) return;
    if (landing.section == "today") {
      Tab moving = *tab;
      moving.group = std::atoi(landing.group.c_str());
      std::erase_if(tabs_, [&](const Tab& t) { return t.id == id; });
      const auto before = end.empty() ? tabs_.end()
                                      : std::find_if(tabs_.begin(), tabs_.end(), [&](const Tab& t) { return "t" + std::to_string(t.id) == end; });
      tabs_.insert(before, moving);
    } else {
      PlaceEntry(key, landing.section, landing.folder);
      if (!end.empty() && std::find(order_.begin(), order_.end(), end) != order_.end()) {
        std::erase(order_, key);
        order_.insert(std::find(order_.begin(), order_.end(), end), key);
      }
    }
  }
  SortTabs();
  RebuildTabRows();
  Relayout();
  SaveTabs();
  int place = 0;
  for (const core::SidebarRowPlace& row : SidebarRows()) {
    if (row.kind != 'd') ++place;
    if (row.key == key) break;
  }
  CHECK_TRACE("dragged a " << (key[0] == 'f' ? "folder" : "tab") << " to " << landing.section << (landing.folder.empty() ? "" : ", in a folder")
                           << ", row " << place);
}

void BrowserWindow::ShowDropLine(const std::optional<core::SidebarLanding>& landing) {
  const CefRect list = tab_clip_->GetBoundsInScreen();
  if (!landing || landing->line < list.y || landing->line > list.y + list.height) {
    if (drop_line_ && drop_line_->IsValid()) drop_line_->SetVisible(false);
    return;
  }
  if (!drop_line_ || !drop_line_->IsValid()) {
    CefRefPtr<CefPanel> line = CefPanel::CreatePanel(nullptr);
    line->SetToFillLayout();
    drop_line_ = window_->AddOverlayView(line, CEF_DOCKING_MODE_CUSTOM, false);
    if (!drop_line_) return;
    PaintOverlay(line, kAegean);
  }
  const CefRect window = window_->GetClientAreaBoundsInScreen();
  const int inset = 8 + 16 * landing->depth;
  drop_line_->SetBounds(CefRect(list.x - window.x + inset, landing->line - window.y - kLineHeight / 2, list.width - inset - 8, kLineHeight));
  drop_line_->SetVisible(true);
}

// ---- The edge --------------------------------------------------------------------

bool BrowserWindow::OverSidebarEdge(const CefPoint& at) {
  if (!window_ || !sidebar_ || !sidebar_->IsVisible() || !sidebar_shown_ || window_closing_ || !PointerIn(window_->GetWindowHandle())) return false;
  const CefRect side = sidebar_->GetBoundsInScreen();
  if (at.y < side.y || at.y >= side.y + side.height) return false;
  // How far the pointer is outside the sidebar, on the page's side.
  const int out = core::SidebarOnRight() ? side.x - at.x : at.x - (side.x + side.width - 1);
  return out >= -kEdgeInside && out <= kEdgeOutside && !UnderOverlay(at);
}

void BrowserWindow::ResizeSidebar(int width) {
  if (width > 0) sidebar_width_ = width;
  if ((width > 0) != sidebar_shown_) ToggleSidebar();
  for (BrowserWindow* window : Windows()) {
    if (!window->sidebar_) continue;
    window->sidebar_->InvalidateLayout();
    if (window->tab_divider_) window->tab_divider_->InvalidateLayout();
    window->Relayout();
  }
}

// ---- The pointer -----------------------------------------------------------------

PointerDrag::Press BrowserWindow::SidebarPress(const CefPoint& at) {
  PressBesideFolderPreview(at);
  PressBesideAppMenu(at);
  hover_serial_++;  // a press on a folder waiting to be previewed is a press
  const auto now = std::chrono::steady_clock::now();
  drag_ = SidebarDrag();
  drag_.start = drag_.last = at;
  drag_.moved_at = now;
  if (OverSidebarEdge(at)) {
    if (now - edge_pressed_ < kTwoClicks) {
      // Two quick presses: the width its drag snaps to, as on the Mac.
      edge_pressed_ = {};
      ResizeSidebar(kSnapWidth);
      core::SaveSidebarWidth(sidebar_width_);
      CHECK_TRACE("sidebar width " << sidebar_width_);
      return PointerDrag::Press::kTake;
    }
    edge_pressed_ = now;
    drag_.kind = SidebarDrag::Kind::kEdge;
    drag_.right = core::SidebarOnRight();
    core::BeginSidebarResize(SidebarWide());
    return PointerDrag::Press::kTake;
  }
  if (PressTabBar(at)) return PointerDrag::Press::kTake;
  if (!core::ArgoCoreLoaded() || !OverSidebar(at) || !Holds(tab_clip_->GetBoundsInScreen(), at)) return PointerDrag::Press::kNotMine;
  for (const core::SidebarRowPlace& row : SidebarRows()) {
    if (at.y < row.top || at.y >= row.top + row.height || (row.kind != 't' && row.kind != 'f')) continue;
    // Its close button and the like keep their own presses; a local site's host and port drag with the row.
    const Tab* tab = row.kind == 't' ? FindTab(std::atoi(row.key.c_str() + 1)) : nullptr;
    const Folder* folder = row.kind == 'f' ? FindFolder(row.key.substr(1)) : nullptr;
    if (!tab && !folder) return PointerDrag::Press::kNotMine;
    const std::vector<CefRefPtr<CefLabelButton>> own =
        tab ? std::vector<CefRefPtr<CefLabelButton>>{tab->close, tab->mute} : std::vector<CefRefPtr<CefLabelButton>>{folder->more};
    for (const CefRefPtr<CefLabelButton>& button : own) {
      if (button && button->IsVisible() && Holds(button->GetBoundsInScreen(), at)) return PointerDrag::Press::kNotMine;
    }
    drag_.kind = SidebarDrag::Kind::kRow;
    drag_.key = row.key;
    return PointerDrag::Press::kWatch;
  }
  return PointerDrag::Press::kNotMine;
}

void BrowserWindow::SidebarDragged(const CefPoint& at) {
  if (!window_ || window_closing_ || !sidebar_ || !tab_scroll_) return;
  if (drag_.kind == SidebarDrag::Kind::kEdge) {
    const auto now = std::chrono::steady_clock::now();
    const double seconds = std::chrono::duration<double>(now - drag_.moved_at).count();
    const int step = at.x - drag_.last.x;
    if (!step) return;
    const int went = drag_.right ? drag_.start.x - at.x : at.x - drag_.start.x;
    drag_.last = at;
    drag_.moved_at = now;
    drag_.going = true;
    ResizeSidebar(core::SidebarResizedTo(went, seconds > 0 ? std::abs(step) / seconds : 0));
    return;
  }
  if (drag_.kind == SidebarDrag::Kind::kBar) {
    DragTabBar(at);
    return;
  }
  if (drag_.kind != SidebarDrag::Kind::kRow || drag_.off) return;
  if (!drag_.going) {
    if (std::abs(at.x - drag_.start.x) < kDragStart && std::abs(at.y - drag_.start.y) < kDragStart) return;
    drag_.going = true;
    CHECK_TRACE("drag starts");
  }
  // Escape calls it off; so does going away from the list.
  if (EscapeHeld()) drag_.off = true;
  const CefRect list = tab_clip_->GetBoundsInScreen();
  const bool near_list = at.x >= list.x - 24 && at.x < list.x + list.width + 24;
  drag_.landing = drag_.off || !near_list ? std::nullopt : core::SidebarDrop(SidebarRows(), drag_.key, at.y);
  ShowDropLine(drag_.landing);
}

void BrowserWindow::SidebarReleased(const CefPoint& at) {
  const SidebarDrag drag = std::exchange(drag_, SidebarDrag());
  if (drop_line_ && drop_line_->IsValid()) drop_line_->Destroy();
  drop_line_ = nullptr;
  if (!drag.going || !window_ || window_closing_) return;
  if (drag.kind == SidebarDrag::Kind::kEdge) {
    edge_pressed_ = {};
    if (sidebar_shown_) core::SaveSidebarWidth(sidebar_width_);
    CHECK_TRACE("sidebar width " << sidebar_width_ << (sidebar_shown_ ? "" : ", hidden"));
    return;
  }
  // The row's button hears the release next: it isn't a click. The rows change once it has.
  row_dragged_ = true;
  CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, std::string key, std::optional<core::SidebarLanding> landing) {
    self->row_dragged_ = false;
    if (!landing || !self->window_ || self->window_closing_) return;
    const int dragged = key[0] == 't' ? std::atoi(key.c_str() + 1) : 0;
    std::vector<int> along = self->Picked();
    std::erase_if(along, [&](int id) { return self->FindTab(id)->split != 0; });
    self->DropRow(key, *landing);
    // One of several picked tabs takes the others along, in their order.
    if (along.size() < 2 || std::find(along.begin(), along.end(), dragged) == along.end()) return;
    if (along.front() != dragged) self->MoveAfter(along.front(), dragged);
    for (size_t i = 1; i < along.size(); ++i) self->MoveAfter(along[i], along[i - 1]);
    if (self->checking_) LOG(WARNING) << "check: dragged " << along.size() << " picked tabs";
  }, CefRefPtr<BrowserWindow>(this), drag.key, drag.landing));
}

void BrowserWindow::TraceSidebar() {
  constexpr int64_t kSettled = 300;
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self) {
    if (!self->window_ || self->window_closing_ || !self->sidebar_ || !self->sidebar_->IsVisible()) return;
    const CefRect side = self->sidebar_->GetBoundsInScreen();
    std::string text = "edge " + std::to_string(core::SidebarOnRight() ? side.x : side.x + side.width - 1) + " " +
                       std::to_string(side.y + side.height / 2) + ", rows";
    for (const core::SidebarRowPlace& row : self->SidebarRows()) {
      if (row.kind != 'd') text += " " + std::to_string(side.x + side.width / 2) + "," + std::to_string(row.top + row.height / 2);
    }
    // The space editor's icons, how many of them are wholly inside it, and Save after them.
    if (self->space_symbols_ && self->space_panel_->IsVisible() && self->space_symbols_->IsVisible()) {
      const CefRect panel = self->space_panel_->GetBoundsInScreen();
      size_t inside = 0;
      std::string places;
      for (const CefRefPtr<CefLabelButton>& icon : self->symbol_buttons_) {
        const CefRect at = icon->GetBoundsInScreen();
        if (at.width > 0 && at.x >= panel.x && at.x + at.width <= panel.x + panel.width) ++inside;
        places += " " + std::to_string(at.x + at.width / 2) + "," + std::to_string(at.y + at.height / 2);
      }
      const CefRect save = self->space_confirm_->GetBoundsInScreen();
      places += " " + std::to_string(save.x + save.width / 2) + "," + std::to_string(save.y + save.height / 2);
      LOG(WARNING) << "check: icons " << inside << " of " << self->symbol_buttons_.size() << " in sight, at" << places;
    }
    if (self->space_panel_ && self->space_panel_->IsVisible()) {
      const CefRect save = self->space_confirm_->GetBoundsInScreen();
      LOG(WARNING) << "check: space editor's Save is " << (save.y + save.height <= side.y + side.height ? "in sight" : "out of sight");
    }
    if (std::exchange(self->sidebar_traced_, text) != text) {
      LOG(WARNING) << "check: sidebar " << text;
      const CefRect menu = self->menu_->GetBoundsInScreen();
      LOG(WARNING) << "check: menu button is at " << menu.x + menu.width / 2 << " " << menu.y + menu.height / 2;
      const CefRect field = self->address_->GetBoundsInScreen();
      LOG(WARNING) << "check: address field is at " << field.x + field.width / 2 << " " << field.y + field.height / 2;
      if (self->tab_bar_ && self->tab_bar_->IsDrawn()) {
        const CefRect thumb = self->tab_thumb_->GetBoundsInScreen();
        LOG(WARNING) << "check: tab bar is at " << thumb.x + thumb.width / 2 << " " << thumb.y + thumb.height / 2;
      }
    }
    // What its views paint: the space's colour, and the shown tab's row its own from end to end.
    const Tab* shown = self->ShownTab();
    if (!shown || !self->new_tab_) return;
    std::string wrong;
    const auto paints = [&wrong](const char* name, CefRefPtr<CefView> view, cef_color_t color) {
      if (view && view->GetBackgroundColor() != color) wrong += std::string(" ") + name;
    };
    const auto plain = [self](CefRefPtr<CefPanel> row) { return RowPointed(row) ? self->PointedColor() : self->SidebarColor(); };
    paints("new-tab", self->new_tab_, plain(self->new_tab_row_));
    paints("space", self->space_label_, plain(self->space_row_));
    paints("list", self->tab_list_, self->SidebarColor());
    paints("row", shown->row, self->ShownColor());
    paints("title", shown->label, self->ShownColor());
    paints("close", shown->close, self->ShownColor());
    // Under a list that ends early is the theme's colour, which can be another space's.
    if (self->tab_scroll_->IsDrawn() && self->tab_list_->GetBounds().height < self->tab_scroll_->GetBounds().height) wrong += " below-the-list";
    // A scroll bar only beside a list that is too long; the engine's own never one across, nor in sight.
    const CefRect scroll = self->tab_scroll_->GetBounds(), clip = self->tab_clip_->GetBounds();
    const bool fits = self->tab_list_->GetPreferredSize().height <= clip.height;
    if (self->tab_scroll_->IsDrawn() && self->tab_scroll_->HasVerticalScrollbar() &&
        scroll.width - self->tab_scroll_->GetVerticalScrollbarWidth() < clip.width) {
      LOG(WARNING) << "check: the engine's scroll bar is in sight: " << scroll.width << " around " << clip.width;
    }
    if (self->tab_scroll_->IsDrawn() &&
        (self->tab_scroll_->HasHorizontalScrollbar() ||
         (fits && (self->tab_scroll_->HasVerticalScrollbar() || self->tab_bar_->IsVisible())))) {
      LOG(WARNING) << "check: scroll bars around tabs that fit";
    }
    // A row that grew takes the ones below it out of sight. Its words may ask for a little more than the row's height.
    int tallest = 0;
    for (const CefRefPtr<CefPanel>& row : {self->nav_, self->space_row_, self->new_tab_row_, shown->row}) {
      if (row && row->IsDrawn()) tallest = (std::max)(tallest, row->GetBounds().height);
    }
    if (tallest > core::kRowHeight + 8) LOG(WARNING) << "check: a sidebar row is too tall: " << tallest;
    const std::string colors = wrong.empty() ? "sidebar in its colors" : "sidebar colors wrong:" + wrong;
    if (std::exchange(self->colors_traced_, colors) != colors) LOG(WARNING) << "check: " << colors;
  }, CefRefPtr<BrowserWindow>(this)), kSettled);
}

// static
void BrowserWindow::WatchSidebar() {
  static BrowserWindow* pressed = nullptr;  // the window of the drag under way
  PointerDrag drag;
  drag.pressed = [](const CefPoint& at) {
    for (BrowserWindow* window : Windows()) {
      const PointerDrag::Press press = window->SidebarPress(at);
      if (press == PointerDrag::Press::kNotMine) continue;
      pressed = window;
      return press;
    }
    return PointerDrag::Press::kNotMine;
  };
  const auto held = []() -> BrowserWindow* {
    const std::vector<BrowserWindow*> open = Windows();
    return std::find(open.begin(), open.end(), pressed) != open.end() ? pressed : nullptr;
  };
  drag.moved = [held](const CefPoint& at) {
    if (BrowserWindow* window = held()) window->SidebarDragged(at);
  };
  drag.released = [held](const CefPoint& at) {
    if (BrowserWindow* window = held()) window->SidebarReleased(at);
    pressed = nullptr;
  };
  drag.over_edge = [](const CefPoint& at) {
    for (BrowserWindow* window : Windows()) {
      if (window->OverSidebarEdge(at)) return true;
    }
    return false;
  };
  drag.passed = [](const CefPoint& at) {
    for (BrowserWindow* window : Windows()) {
      window->FolderHover(at);
      window->WatchTabScroll(at);
    }
  };
  WatchPointerDrags(std::move(drag));
  WatchWheel([](const CefPoint& at, double right, double down, bool shift) {
    for (BrowserWindow* window : Windows()) {
      if (window->OverSidebar(at)) return window->SidebarWheel(right, down, shift);
    }
    return false;
  });
}

bool BrowserWindow::SidebarWheel(double right, double down, bool shift) {
  if (own_space_ || spaces_.size() < 2) return false;
  const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
  const core::SpaceSwipe::Step step = space_swipe_.Wheel(right, down, shift, now);
  if (step.spaces) {
    // Outside the hook, and not around the ends, as on the Mac.
    CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, int by) {
      if (!self->window_ || self->window_closing_) return;
      const auto here = std::find_if(self->spaces_.begin(), self->spaces_.end(), [&](const auto& s) { return s.id == self->space_; });
      if (here == self->spaces_.end() || (by > 0 ? here + 1 == self->spaces_.end() : here == self->spaces_.begin())) return;
      if (self->checking_) LOG(WARNING) << "check: swiped to the " << (by > 0 ? "next" : "previous") << " space";
      self->StepSpace(by);
    }, CefRefPtr<BrowserWindow>(this), step.spaces));
  }
  return step.taken;
}

}  // namespace argo
