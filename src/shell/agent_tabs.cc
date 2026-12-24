// The person's tabs as agents use them (src/shell/agents.cc): listed, opened, shown, closed, renamed, muted, put to
// sleep, and a page to work in. Never an incognito, Stronghold or Blank Window's, and never Argo's own pages.
#include <algorithm>
#include <cctype>
#include <chrono>
#include <utility>

#include "core/address.h"
#include "core/argocore.h"
#include "core/start_page.h"
#include "include/base/cef_logging.h"
#include "include/views/cef_fill_layout.h"
#include "include/wrapper/cef_helpers.h"
#include "shell/app.h"
#include "shell/browser_window.h"

namespace argo {

namespace {

constexpr char kNotOpen[] = "That tab is in a space that isn\xE2\x80\x99t open. tab_show opens it.";
constexpr char kOwnPage[] = "Argo\xE2\x80\x99s own pages are closed to agents.";

std::string Lower(std::string text) {
  for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return text;
}

CefRefPtr<CefDictionaryValue> Say(const char* key, const std::string& text) {
  CefRefPtr<CefDictionaryValue> values = CefDictionaryValue::Create();
  values->SetString(key, text);
  return values;
}

}  // namespace

// static
BrowserWindow* BrowserWindow::AgentHome() {
  BrowserWindow* last = nullptr;
  for (BrowserWindow* window : Windows()) {
    if (!window->TakesAgents()) continue;
    if (!last || window->activated_ > last->activated_) last = window;
  }
  return last;
}

bool BrowserWindow::TakesAgents() const { return window_ && !window_closing_ && !own_space_ && !space_.empty(); }

// static
CefRefPtr<CefWindow> BrowserWindow::AgentWindow(const std::string& tab) {
  if (!tab.empty()) {
    for (BrowserWindow* window : Windows()) {
      if (window->TakesAgents() && window->AgentTab(tab).first) return window->window_;
    }
  }
  const BrowserWindow* home = AgentHome();
  return home ? home->window_ : nullptr;
}

std::pair<BrowserWindow::Tab*, std::string> BrowserWindow::AgentTab(const std::string& id) {
  const std::string wanted = Lower(id);
  for (Tab& tab : tabs_) {
    if (!tab.saved_id.empty() && Lower(tab.saved_id) == wanted) return {&tab, space_};
  }
  for (auto& [space, parked] : parked_) {
    if (space.rfind("released:", 0) == 0) continue;  // another window has them now
    for (Tab& tab : parked.tabs) {
      if (!tab.saved_id.empty() && Lower(tab.saved_id) == wanted) return {&tab, space};
    }
  }
  return {nullptr, std::string()};
}

// static
CefRefPtr<CefBrowser> BrowserWindow::AgentBrowser(int browser_id) {
  auto page_of = [&](Tab& tab) -> CefRefPtr<CefBrowser> {
    if (tab.browser_id != browser_id || !tab.view || tab.unloading) return nullptr;
    return tab.view->GetBrowser();
  };
  if (!browser_id) return nullptr;
  for (BrowserWindow* window : Windows()) {
    if (!window->TakesAgents()) continue;
    for (Tab& tab : window->tabs_) {
      if (CefRefPtr<CefBrowser> page = page_of(tab)) return page;
    }
    for (auto& [space, parked] : window->parked_) {
      for (Tab& tab : parked.tabs) {
        if (CefRefPtr<CefBrowser> page = page_of(tab)) return page;
      }
    }
  }
  return nullptr;
}

// static
CefRefPtr<CefDictionaryValue> BrowserWindow::AgentTabs(const std::string& op, CefRefPtr<CefDictionaryValue> asked) {
  CEF_REQUIRE_UI_THREAD();
  if (op == "tabs") return AgentList();
  if (op == "open") {
    BrowserWindow* home = AgentHome();
    return home ? home->AgentOpen(asked) : nullptr;
  }
  if (op == "folder") {
    const std::string wanted = Lower(asked->GetString("space").ToString());
    BrowserWindow* home = AgentHome();
    if (wanted.empty()) return home ? home->AgentFolder(asked) : nullptr;
    for (BrowserWindow* window : Windows()) {
      if (window->TakesAgents() && Lower(window->space_) == wanted) return window->AgentFolder(asked);
    }
    return Say("problem", "That space isn\xE2\x80\x99t on screen. tab_show of one of its tabs goes there.");
  }
  const std::string id = asked->GetString("tab").ToString();
  for (BrowserWindow* window : Windows()) {
    if (!window->TakesAgents()) continue;
    const auto [tab, space] = window->AgentTab(id);
    if (!tab) continue;
    if (op == "page") return window->AgentPage(*tab, space);
    if (op == "show") return window->AgentShow(tab->id, space, asked->GetBool("activate"));
    if (op == "closeTab") return window->AgentClose(tab->id, space, asked->GetBool("owned"));
    if (op == "move") return window->AgentMove(tab->id, space, asked);
    if (op == "update") return window->AgentUpdate(tab->id, space, asked);
    return nullptr;
  }
  // A tab of a space no window has opened yet: only sidebar.json knows it.
  BrowserWindow* home = AgentHome();
  for (const core::SpaceInfo& space : core::LoadSpaces()) {
    for (const core::SavedTab& saved : core::LoadSidebarTabs(space.id)) {
      if (!home || saved.folder || saved.split || Lower(saved.id) != Lower(id)) continue;
      if (op != "show") {
        return Say("problem", kNotOpen);
      }
      home->SwitchSpace(space.id);
      const Tab* tab = home->AgentTab(id).first;
      return tab ? home->AgentShow(tab->id, space.id, asked->GetBool("activate")) : nullptr;
    }
  }
  return nullptr;
}

// static
CefRefPtr<CefDictionaryValue> BrowserWindow::AgentList() {
  const BrowserWindow* front = AgentHome();
  CefRefPtr<CefDictionaryValue> list = CefDictionaryValue::Create();
  for (BrowserWindow* window : Windows()) {
    if (!window->TakesAgents()) continue;
    window->SaveTabs();  // the server reads the rest from the file
    auto add = [&](const Tab& tab, bool here) {
      if (tab.saved_id.empty() || core::IsBuiltInPage(tab.url)) return;
      CefRefPtr<CefDictionaryValue> row = CefDictionaryValue::Create();
      row->SetString("url", tab.url);
      row->SetString("title", tab.title);
      row->SetBool("loaded", tab.view && !tab.unloading);
      row->SetBool("selected", here && tab.id == window->shown_);
      row->SetBool("active", here && tab.id == window->shown_ && window == front);
      list->SetDictionary(Lower(tab.saved_id), row);
    };
    for (const Tab& tab : window->tabs_) add(tab, true);
    for (const auto& [space, parked] : window->parked_) {
      if (space.rfind("released:", 0) == 0) continue;
      for (const Tab& tab : parked.tabs) add(tab, false);
    }
  }
  CefRefPtr<CefDictionaryValue> answer = CefDictionaryValue::Create();
  answer->SetDictionary("tabs", list);
  return answer;
}

CefRefPtr<CefDictionaryValue> BrowserWindow::AgentOpen(CefRefPtr<CefDictionaryValue> asked) {
  const std::string url = asked->GetString("url").ToString();
  const std::string wanted = Lower(asked->GetString("space").ToString());
  const bool select = asked->GetBool("select"), activate = asked->GetBool("activate");
  BrowserWindow* window = this;
  if (!wanted.empty() && wanted != Lower(space_)) {
    window = nullptr;
    for (BrowserWindow* other : Windows()) {
      if (other->TakesAgents() && Lower(other->space_) == wanted) window = other;
    }
    if (!window) {
      if (!select) {
        return Say("problem", "That space isn\xE2\x80\x99t on screen. Set select to true to go there, or leave space out.");
      }
      for (const core::SpaceInfo& space : core::LoadSpaces()) {
        if (Lower(space.id) == wanted) SwitchSpace(space.id);
      }
      if (Lower(space_) != wanted) return nullptr;
      window = this;
    }
  }
  CefBrowserSettings settings;
  const int id = window->AddTab(
      CefBrowserView::CreateBrowserView(window, window->FirstLoad(url), settings, nullptr, window->SpaceContext(), window));
  Tab* tab = window->FindTab(id);
  tab->url = url;
  window->SizeForAgent(*tab);
  window->RefreshTabRow(*tab);
  if (select) window->ShowTab(id);
  window->SaveTabs();
  if (activate) window->Activate();
  tab = window->FindTab(id);
  if (!tab || tab->saved_id.empty()) return nullptr;
  if (checking_) LOG(WARNING) << "check: agents: opened " << url.substr(0, 80) << (select ? "" : " behind");
  return Say("tab", Lower(tab->saved_id));
}

void BrowserWindow::SizeForAgent(Tab& tab) {
  // A page never on screen has no size, so nothing in it can be seen or clicked. It gets the room it will have there:
  // laid out as if shown, over the page in front, and hidden again before the window draws.
  if (!tab.view || tab.view->IsVisible() || !content_) return;
  const CefRect room = content_->GetBounds(), had = tab.view->GetBounds();
  // One pixel is what a view has when it is only added (GetPreferredSize).
  if (room.width <= 0 || room.height <= 0 || (had.width > 1 && had.height > 1)) return;
  content_->SetToFillLayout();
  tab.view->SetVisible(true);
  content_->Layout();
  tab.view->SetVisible(false);
  LayoutContent();
  if (checking_) {
    const CefRect has = tab.view->GetBounds();
    LOG(WARNING) << "check: agents: a page behind has " << has.width << "x" << has.height;
  }
}

CefRefPtr<CefDictionaryValue> BrowserWindow::AgentPage(Tab& tab, const std::string& space) {
  if (core::IsBuiltInPage(tab.url)) return Say("problem", kOwnPage);
  CefRefPtr<CefDictionaryValue> answer = CefDictionaryValue::Create();
  answer->SetString("url", tab.url);
  if (tab.unloading) {  // its last page is still closing
    answer->SetInt("page", 0);
    answer->SetBool("loading", true);
    answer->SetBool("woke", true);
    return answer;
  }
  bool woke = false;
  if (!tab.view) {
    CefRefPtr<CefRequestContext> context;
    for (const core::SpaceInfo& info : spaces_) {
      if (info.id == space) context = ProfileContext(info.profile);
    }
    tab.asleep = false;
    CefBrowserSettings settings;
    tab.view = CefBrowserView::CreateBrowserView(this, FirstLoad(tab.url), settings, nullptr, context, this);
    tab.view->SetVisible(false);
    content_->AddChildView(tab.view);
    if (CefRefPtr<CefBrowser> page = tab.view->GetBrowser()) {
      tab.browser_id = page->GetIdentifier();
      if (tab.muted) page->GetHost()->SetAudioMuted(true);
    }
    if (space == space_) RefreshTabRow(tab);
    woke = true;
    if (checking_) LOG(WARNING) << "check: agents: woke " << tab.url.substr(0, 80);
  }
  SizeForAgent(tab);
  // It stays while an agent works in it.
  tab.sleep_after = std::chrono::steady_clock::now() + std::chrono::minutes(10);
  CefRefPtr<CefBrowser> page = tab.view->GetBrowser();
  const std::string at = page ? page->GetMainFrame()->GetURL().ToString() : std::string();
  // A new page is blank until Argo's own script is in (FirstLoad): not the tab's page yet.
  const bool blank = at.empty() || (at == "about:blank" && tab.url != "about:blank");
  answer->SetInt("page", page ? page->GetIdentifier() : 0);
  answer->SetBool("loading", blank || tab.loading || (page && page->IsLoading()));
  answer->SetBool("woke", woke || blank);
  return answer;
}

CefRefPtr<CefDictionaryValue> BrowserWindow::AgentShow(int id, const std::string& space, bool activate) {
  if (space != space_) SwitchSpace(space, id);
  if (!FindTab(id)) return nullptr;
  ShowTab(id);
  if (activate) Activate();
  return Say("status", "shown");
}

CefRefPtr<CefDictionaryValue> BrowserWindow::AgentClose(int id, const std::string& space, bool owned) {
  Tab* tab = FindHeldTab(id);
  if (!tab) return nullptr;
  if (tab->section != "today" || (tab->split && !owned)) {
    return Say("problem", "Pinned tabs, favorites and split panes this connection did not open stay open.");
  }
  if (space == space_) {
    if (tabs_.size() == 1) NewTab(std::string());  // the window keeps a tab
    CloseTab(id);
    return Say("status", "closed");
  }
  // In a space this window left: it goes from the file here, and its page closes.
  const std::string saved = tab->saved_id;
  core::ArchiveTab(tab->url, tab->title, saved, space, "manual");
  if (CefRefPtr<CefBrowser> page = tab->view ? tab->view->GetBrowser() : nullptr) {
    tab->saved_id.clear();
    page->GetHost()->CloseBrowser(true);  // OnBeforeClose takes it off the parked list
  } else {
    std::erase_if(parked_[space].tabs, [&](const Tab& t) { return t.id == id; });
  }
  core::RemoveFromSidebar({saved});
  return Say("status", "closed");
}

CefRefPtr<CefDictionaryValue> BrowserWindow::AgentMove(int id, const std::string& space,
                                                       CefRefPtr<CefDictionaryValue> asked) {
  if (space != space_) return Say("problem", kNotOpen);
  const Tab* tab = FindTab(id);
  if (!tab) return nullptr;
  if (tab->split) return Say("problem", "This tab is in a split; move the split in the browser.");
  // Everything asked for is looked up before anything moves.
  int after = 0;
  if (asked->HasKey("after")) {
    const std::string wanted = Lower(asked->GetString("after").ToString());
    for (const Tab& other : tabs_) {
      if (other.id != id && !other.split && !other.saved_id.empty() && Lower(other.saved_id) == wanted) after = other.id;
    }
    if (!after) return Say("problem", "after must be another tab of the same space from tabs_list that isn\xE2\x80\x99t in a split.");
  }
  if (asked->HasKey("folder")) {
    const std::string name = asked->GetString("folder").ToString();
    std::string into, section, names;
    for (const Folder& folder : folders_) {
      if (folder.live) continue;  // it holds what its service says
      if (into.empty() && Lower(folder.name) == Lower(name)) {
        into = folder.id;
        section = folder.section;
      }
      names += (names.empty() ? "" : ", ") + folder.name;
    }
    if (into.empty()) {
      return Say("problem", "No folder is called " + name + " in this space. Folders: " + (names.empty() ? "none" : names) +
                                ". folder_create makes one.");
    }
    MoveToSection(id, section, into);
  } else if (asked->HasKey("section")) {
    const std::string section = asked->GetString("section").ToString();
    MoveToSection(id, section == "favorites" ? "favorite" : section);
  }
  if (after) MoveAfter(id, after);
  tab = FindTab(id);
  if (!tab) return nullptr;
  CefRefPtr<CefDictionaryValue> answer = Say("status", "moved");
  answer->SetString("section", tab->section == "favorite" ? "favorites" : tab->section);
  if (const Folder* folder = FindFolder(tab->parent)) answer->SetString("folder", folder->name);
  return answer;
}

CefRefPtr<CefDictionaryValue> BrowserWindow::AgentFolder(CefRefPtr<CefDictionaryValue> asked) {
  std::vector<int> ids;
  CefRefPtr<CefListValue> wanted = asked->GetList("tabs");
  for (size_t i = 0; wanted && i < wanted->GetSize(); ++i) {
    const auto [tab, space] = AgentTab(wanted->GetString(i).ToString());
    if (!tab || space != space_ || tab->split) {
      return Say("problem", "tabIds must be tabs of that space from tabs_list that aren\xE2\x80\x99t in a split.");
    }
    ids.push_back(tab->id);
  }
  const std::string name = asked->GetString("name").ToString();
  const std::string folder = AddFolder(std::string(), name, "pinned", std::string());
  SetFolderOpen(*FindFolder(folder), true);
  for (const int id : ids) MoveToSection(id, "pinned", folder);
  RebuildTabRows();
  Relayout();
  SaveTabs();
  if (checking_) LOG(WARNING) << "check: agents: a folder of " << ids.size();
  CefRefPtr<CefDictionaryValue> answer = Say("folder", name);
  answer->SetInt("tabs", static_cast<int>(ids.size()));
  return answer;
}

CefRefPtr<CefDictionaryValue> BrowserWindow::AgentUpdate(int id, const std::string& space,
                                                         CefRefPtr<CefDictionaryValue> asked) {
  Tab* tab = FindHeldTab(id);
  if (!tab) return nullptr;
  std::string status = "updated";
  if (asked->HasKey("sleep") && asked->GetBool("sleep")) {
    if (tab->view && tab->view->IsVisible() && space == space_) {
      return Say("problem", "The tab is on screen, so it stays awake.");
    }
    if (tab->view) {
      AskToSleep(id, "agent");
      status = "going to sleep, unless the page holds typed text, a call or sound";
    }
  }
  if (asked->HasKey("title")) tab->name = core::Trim(asked->GetString("title").ToString());
  if (asked->HasKey("muted")) {
    tab->muted = asked->GetBool("muted");
    if (CefRefPtr<CefBrowser> page = tab->view ? tab->view->GetBrowser() : nullptr) {
      page->GetHost()->SetAudioMuted(tab->muted);
    }
  }
  if (space == space_) {
    RefreshTabRow(*tab);
    SaveTabs();
    return Say("status", status);
  }
  // A space this window left is saved as it was then.
  std::vector<core::SavedTab> saved = core::LoadSidebarTabs(space);
  for (core::SavedTab& line : saved) {
    if (line.id != tab->saved_id) continue;
    line.name = tab->name;
    line.muted = tab->muted;
  }
  core::SaveSidebarTabs(saved, space);
  return Say("status", status);
}

}  // namespace argo
