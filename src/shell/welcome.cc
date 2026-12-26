// The first launch's welcome (the Mac's onboarding): Argo's own page in a window over the browser's, a step at a time. What
// it offers and may change is ArgoCore's (Welcome.swift). It shows until it is finished, skipped or closed; quitting Argo
// with it open shows it again.
#include <cstdlib>
#include <string>
#include <vector>

#include "core/argocore.h"
#include "core/start_page.h"
#include "include/base/cef_callback.h"
#include "include/cef_parser.h"
#include "include/cef_task.h"
#include "include/wrapper/cef_closure_task.h"
#include "shell/boost_window.h"
#include "shell/browser_window.h"
#include "shell/site_icons.h"
#include "shell/default_browser.h"

#define CHECK_TRACE(msg)                             \
  do {                                               \
    if (checking_) LOG(WARNING) << "check: " << msg; \
  } while (false)

namespace argo {

void BrowserWindow::OpenWelcome() {
  if (!window_ || window_closing_ || own_space_ || !core::ArgoCoreLoaded()) return;
  welcome_sources_ = ImportSources();
  welcome_sites_.clear();
  // The website check runs a copy Windows doesn't know.
  const bool offers_default = checking_ || (ArgoRegistered() && !ArgoIsDefault());
  const std::string state = core::WelcomeState(welcome_sources_, offers_default);
  if (state.empty()) return;
  BoostWindow::OpenOver("Welcome to Argo", core::WelcomePageUrl(state, boost_token_), boost_token_, window_->GetBoundsInScreen(),
                        [self = CefRefPtr<BrowserWindow>(this)](const std::string& key, const std::string& hex) {
                          self->WelcomeChanged(key, core::TextFromHex(hex));
                        });
  CHECK_TRACE("welcome open, " << welcome_sources_.size() << " browsers to import from");
}

void BrowserWindow::WelcomeChanged(const std::string& key, const std::string& value) {
  if (key == "done" || key == "closed") {
    const bool saved = core::ChangeSetting("welcomed", "1");
    CHECK_TRACE("welcome " << (key == "closed" ? key : value) << (saved ? ", saved" : ", not saved"));
    BoostWindow::CloseOpen();
    if (window_ && !window_closing_) Activate();
    return;
  }
  if (!window_ || window_closing_) return;
  if (key == "default") {
    RunCommand("setDefaultBrowser");
  } else if (key == "import") {
    WelcomeImport(static_cast<size_t>(std::strtoul(value.c_str(), nullptr, 10)));
  } else if (key == "sites") {
    SaveTabs();
    const bool added = core::AddWelcomeFavorites(space_, value, welcome_sites_);
    if (added) ReloadFavorites(false);
    BoostWindow::TakeKeys();
    CHECK_TRACE("welcome favorites " << value << (added ? " added" : " not added"));
  } else if (key == "color") {
    const bool saved = core::ChangeSpaceTheme(space_, "preset", value);
    if (saved) SpacesChanged();
    BoostWindow::TakeKeys();
    CHECK_TRACE("welcome color " << value << (saved ? " saved" : " unchanged"));
  } else if (core::WelcomeMayChange(key, value)) {
    ApplySetting(key, value);
  }
}

void BrowserWindow::WelcomeImport(size_t index) {
  if (index >= welcome_sources_.size()) return;
  const core::ImportSource& source = welcome_sources_[index];
  SaveTabs();
  std::vector<std::string> added;
  int open_tabs = 0;
  const int count = core::ImportBookmarks(source, &added, &open_tabs);
  LookAgainForSiteIcons();
  const bool imported = count >= 0 && !added.empty();
  if (imported) {
    // A fresh install's one empty space only gets in the way of the real ones.
    const std::string empty = core::SpaceTabs(space_).empty() ? space_ : std::string();
    SpacesChanged();
    SwitchSpace(added.front());
    if (!empty.empty() && space_ != empty && core::DeleteSpace(empty)) {
      CloseParked(empty);
      SpacesChanged();
      CHECK_TRACE("welcome: the empty space went");
    }
  }
  CHECK_TRACE("welcome imported " << count << " bookmarks and " << open_tabs << " open tabs from " << source.name << " into "
                                  << added.size() << " spaces");
  CefRefPtr<CefDictionaryValue> said = CefDictionaryValue::Create();
  said->SetBool("imported", imported);
  // The sites visited most in that browser, the first four picked, as on the Mac.
  std::vector<core::WelcomeSite> sites;
  if (imported) sites = core::WelcomeSites(source);
  if (!sites.empty() && sites.front().visited) {
    CefRefPtr<CefListValue> names = CefListValue::Create();
    CefRefPtr<CefListValue> visited = CefListValue::Create();
    for (size_t i = 0; i < sites.size(); ++i) {
      names->SetString(i, sites[i].name);
      if (sites[i].visited && i < 4) visited->SetInt(i, static_cast<int>(i));
    }
    said->SetList("sites", names);
    said->SetList("visited", visited);
    CHECK_TRACE("welcome offers " << sites.front().name << " first, of " << sites.size() << " sites");
    welcome_sites_ = std::move(sites);
  }
  said->SetString("note", count < 0 ? "Argo couldn\xE2\x80\x99t read " + source.name + "."
                                    : core::WelcomeImported(count, open_tabs, source.name));
  CefRefPtr<CefValue> value = CefValue::Create();
  value->SetDictionary(said);
  // Showing the new space gives its page the keys and brings that window forward: the welcome goes on after that.
  constexpr int64_t kSettled = 400;
  CefPostDelayedTask(TID_UI, base::BindOnce([](std::string script) {
    BoostWindow::TakeKeys();
    BoostWindow::Run(script);
  }, "window.argoWelcome&&argoWelcome(" + CefWriteJSON(value, JSON_WRITER_DEFAULT).ToString() + ")"), kSettled);
}

}  // namespace argo
