// The cards at the sidebar's foot for music and videos in tabs out of sight (the Mac's NowPlaying): go to the tab, play or
// pause it, or put the card away. The engine says when a page starts to sound. Only then, and only once its tab is out
// of sight, is the page asked what plays in it.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "include/base/cef_callback.h"
#include "include/cef_task.h"
#include "include/views/cef_box_layout.h"
#include "include/wrapper/cef_closure_task.h"
#include "shell/browser_window.h"
#include "shell/row_paint.h"
#include "shell/tab_icon.h"

#define CHECK_TRACE(msg)                             \
  do {                                               \
    if (checking_) LOG(WARNING) << "check: " << msg; \
  } while (false)

namespace argo {
namespace {

constexpr char kMediaGroup[] = "argo-media";  // DevTools' name for what the lists hold on to

// The text at `outer`.`key` of a DevTools answer, "" when it isn't there.
std::string TextIn(CefRefPtr<CefDictionaryValue> answer, const char* outer, const char* key) {
  CefRefPtr<CefDictionaryValue> inner = answer && answer->GetType(outer) == VTYPE_DICTIONARY ? answer->GetDictionary(outer) : nullptr;
  return inner && inner->GetType(key) == VTYPE_STRING ? inner->GetString(key).ToString() : std::string();
}

}  // namespace

bool BrowserWindow::GetAudioParameters(CefRefPtr<CefBrowser> browser, CefAudioParameters& params) {
  // Inside the engine's own change of state: what follows waits until it is done.
  CefPostTask(TID_UI, base::BindOnce(&BrowserWindow::Sounds, CefRefPtr<BrowserWindow>(this), browser->GetIdentifier()));
  return false;
}

void BrowserWindow::Sounds(int browser_id) {
  if (!window_ || window_closing_) return;
  const Tab* tab = FindTabByBrowser(browser_id);
  for (const auto& [space, parked] : parked_) {
    for (const Tab& other : parked.tabs) {
      if (other.browser_id == browser_id) tab = &other;
    }
  }
  if (!tab || !browser_id) return;
  CHECK_TRACE("a page sounds: " << tab->url.substr(0, 60));
  const auto known = std::find_if(playing_.begin(), playing_.end(), [&](const core::PlayingTab& p) { return p.tab == tab->id; });
  if (known == playing_.end()) {
    core::PlayingTab playing;
    playing.tab = tab->id;
    playing_.push_back(std::move(playing));
  } else {
    known->sounded = true;
    known->state = core::PlayState::kUnknown;
    // Its card stays as it is until the page answers.
    for (const PlayingCard& card : playing_cards_) {
      if (card.tab == known->tab) known->state = core::PlayState::kPlaying;
    }
  }
  AskPlaying();
}

void BrowserWindow::StopPlaying(CefRefPtr<CefBrowser> browser) {
  if (playing_.empty()) return;
  const int id = browser->GetIdentifier();
  const size_t gone = std::erase_if(playing_, [&](const core::PlayingTab& p) {
    const Tab* tab = FindHeldTab(p.tab);
    return !tab || tab->browser_id == id;
  });
  if (gone) ShowPlaying(false);
}

std::vector<int> BrowserWindow::TabsOnScreen() {
  std::vector<int> shown = {shown_};
  const Tab* front = ShownTab();
  for (const Tab& tab : tabs_) {
    if (front && front->split && tab.split == front->split) shown.push_back(tab.id);
    if (tab.video_out) shown.push_back(tab.id);  // its video is in a window of its own
  }
  return shown;
}

void BrowserWindow::AskPlaying() {
  if (playing_.empty() || !window_ || window_closing_) return;
  std::erase_if(playing_, [&](const core::PlayingTab& p) {
    const Tab* tab = FindHeldTab(p.tab);
    return !tab || !tab->view || tab->unloading || p.state == core::PlayState::kGone;
  });
  const std::vector<int> shown = TabsOnScreen();
  std::vector<int> ask;
  for (const core::PlayingTab& p : playing_) {
    if (std::find(shown.begin(), shown.end(), p.tab) == shown.end() && core::AsksAgain(p)) ask.push_back(p.tab);
  }
  for (const int tab : ask) AskPlayer(tab, false);
  ShowPlaying(false);
  if (ask.empty() || std::exchange(play_asked_, true)) return;
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self) {
    self->play_asked_ = false;
    self->AskPlaying();
  }, CefRefPtr<BrowserWindow>(this)), core::kPlayAskMs);
}

void BrowserWindow::AskPlayer(int id, bool toggle) {
  const auto playing = std::find_if(playing_.begin(), playing_.end(), [&](const core::PlayingTab& p) { return p.tab == id; });
  const Tab* tab = FindHeldTab(id);
  CefRefPtr<CefBrowser> browser = tab && tab->view ? tab->view->GetBrowser() : nullptr;
  // A page too busy to answer isn't asked twice; a press is always passed on.
  if (playing == playing_.end() || !browser || (playing->waiting && !toggle)) return;
  playing->waiting = true;
  CefRefPtr<BrowserWindow> self(this);
  const auto ask = [self, browser, id, toggle](const std::string& media) {
    CefRefPtr<CefDictionaryValue> params = CefDictionaryValue::Create();
    params->SetString("objectId", media);
    params->SetString("functionDeclaration", toggle ? core::kMediaToggleFunction : core::kMediaStateFunction);
    params->SetBool("returnByValue", true);
    params->SetBool("awaitPromise", true);
    params->SetBool("userGesture", toggle);
    self->SendDevTools(browser, "Runtime.callFunctionOn", params, [self, id, media](CefRefPtr<CefDictionaryValue> answer) {
      self->PlayerSaid(id, media, TextIn(answer, "result", "value"));
    });
  };
  if (!playing->media.empty()) {
    ask(playing->media);
    return;
  }
  // Every media element of the page, by their prototype: many players never put theirs in the document.
  CefRefPtr<CefDictionaryValue> group = CefDictionaryValue::Create();
  group->SetString("objectGroup", kMediaGroup);
  SendDevTools(browser, "Runtime.releaseObjectGroup", group, [](CefRefPtr<CefDictionaryValue>) {});
  CefRefPtr<CefDictionaryValue> kind = CefDictionaryValue::Create();
  kind->SetString("expression", "HTMLMediaElement.prototype");
  kind->SetString("objectGroup", kMediaGroup);
  SendDevTools(browser, "Runtime.evaluate", kind, [self, browser, id, ask](CefRefPtr<CefDictionaryValue> answer) {
    const std::string prototype = TextIn(answer, "result", "objectId");
    if (prototype.empty()) return self->PlayerSaid(id, std::string(), std::string());
    CefRefPtr<CefDictionaryValue> params = CefDictionaryValue::Create();
    params->SetString("prototypeObjectId", prototype);
    params->SetString("objectGroup", kMediaGroup);
    self->SendDevTools(browser, "Runtime.queryObjects", params, [self, id, ask](CefRefPtr<CefDictionaryValue> found) {
      const std::string media = TextIn(found, "objects", "objectId");
      if (media.empty()) return self->PlayerSaid(id, std::string(), std::string());
      for (core::PlayingTab& p : self->playing_) {
        if (p.tab != id) continue;
        p.media = media;
        p.sounded = false;
      }
      ask(media);
    });
  });
}

void BrowserWindow::PlayerSaid(int id, const std::string& media, const std::string& answer) {
  const auto playing = std::find_if(playing_.begin(), playing_.end(), [&](const core::PlayingTab& p) { return p.tab == id; });
  // The page went meanwhile, or its list was made again.
  if (playing == playing_.end() || playing->media != media) return;
  playing->waiting = false;
  if (core::WantsNewList(*playing, answer)) {
    AskPlayer(id, false);
    return;
  }
  core::TakePlayAnswer(*playing, answer);
  ShowPlaying(false);
}

void BrowserWindow::BuildNowPlaying() {
  playing_panel_ = CefPanel::CreatePanel(nullptr);
  CefBoxLayoutSettings column;
  column.horizontal = false;
  column.between_child_spacing = 4;
  playing_panel_->SetToBoxLayout(column);
  playing_panel_->SetVisible(false);
  sidebar_->AddChildView(playing_panel_);
}

void BrowserWindow::ShowPlaying(bool again) {
  if (!playing_panel_ || !window_ || window_closing_) return;
  playing_panel_->SetBackgroundColor(SidebarColor());
  const std::vector<int> cards = core::PlayingCards(playing_, TabsOnScreen());
  const bool same = !again && std::equal(cards.begin(), cards.end(), playing_cards_.begin(), playing_cards_.end(),
                                         [](int tab, const PlayingCard& card) { return tab == card.tab; });
  if (!same) {
    playing_panel_->RemoveAllChildViews();
    playing_cards_.clear();
    for (const int id : cards) {
      PlayingCard card;
      card.tab = id;
      card.row = CefPanel::CreatePanel(nullptr);
      card.title = MakeButton(std::string(), "Go to tab", false);
      card.title->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_LEFT);
      card.toggle = MakeButton(std::string(), "Pause", false);
      card.dismiss = MakeButton("\xC3\x97", "Stop and hide", true);  // the × of a tab's row
      card.dismiss->SetEnabledTextColors(Secondary());
      for (const CefRefPtr<CefLabelButton>& button : {card.title, card.toggle, card.dismiss}) {
        TurnHighlightOff(button);
        card.row->AddChildView(button);
      }
      LayoutRow(card.row, card.title, 0);
      playing_panel_->AddChildView(card.row);
      PaintRow(card.row, PointedColor(), SidebarColor());
      playing_cards_.push_back(std::move(card));
    }
  }
  for (PlayingCard& card : playing_cards_) {
    const Tab* tab = FindHeldTab(card.tab);
    const auto playing = std::find_if(playing_.begin(), playing_.end(), [&](const core::PlayingTab& p) { return p.tab == card.tab; });
    if (!tab || playing == playing_.end()) continue;
    const bool on = playing->state == core::PlayState::kPlaying;
    const std::string name = core::TabLabel(tab->name.empty() ? tab->title : tab->name, tab->url);
    if (std::exchange(card.shows, (on ? "playing " : "paused ") + name) == (on ? "playing " : "paused ") + name) continue;
    CefRefPtr<CefImage> icon = KeptTabIcon(tab->own_icon);
    if (!icon) icon = tab->icon ? tab->icon : RowIcon(core::RowGlyph::kRing, Secondary());
    card.title->SetImage(CEF_BUTTON_STATE_NORMAL, icon);
    card.title->SetText(name);
    card.title->SetEnabledTextColors(Ink());
    card.title->SetTooltipText(name);
    card.title->SetAccessibleName("Go to " + name);
    card.toggle->SetImage(CEF_BUTTON_STATE_NORMAL, RowIcon(on ? core::RowGlyph::kPause : core::RowGlyph::kPlay, Ink()));
    card.toggle->SetTooltipText(on ? "Pause" : "Play");
    card.toggle->SetAccessibleName((on ? "Pause " : "Play ") + name);
    card.row->Layout();
    CHECK_TRACE("now playing card: " << card.shows);
  }
  if (same) return;
  playing_panel_->SetVisible(!playing_cards_.empty());
  if (again) return;  // the sidebar's colours are being set, and it is laid out as it was
  Relayout();
  CHECK_TRACE("now playing: " << playing_cards_.size() << (playing_cards_.size() == 1 ? " card" : " cards"));
  if (!checking_ || playing_cards_.empty()) return;
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self) {
    if (self->window_closing_ || self->playing_cards_.empty()) return;
    const CefRect toggle = self->playing_cards_.back().toggle->GetBoundsInScreen();
    LOG(WARNING) << "check: now playing button is at " << toggle.x + toggle.width / 2 << " " << toggle.y + toggle.height / 2;
  }, CefRefPtr<BrowserWindow>(this)), 300);
}

bool BrowserWindow::PlayingPressed(CefRefPtr<CefButton> button) {
  for (const PlayingCard& card : playing_cards_) {
    const bool dismiss = button->IsSame(card.dismiss);
    if (button->IsSame(card.title)) {
      // Once this press is done: its card can't go inside it.
      CefPostTask(TID_UI, base::BindOnce(&BrowserWindow::GoToPlaying, CefRefPtr<BrowserWindow>(this), card.tab));
      return true;
    }
    if (!dismiss && !button->IsSame(card.toggle)) continue;
    const auto playing = std::find_if(playing_.begin(), playing_.end(), [&](const core::PlayingTab& p) { return p.tab == card.tab; });
    if (playing == playing_.end()) return true;
    if (!dismiss || playing->state == core::PlayState::kPlaying) AskPlayer(card.tab, true);
    if (dismiss) {
      CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, int tab) {
        std::erase_if(self->playing_, [&](const core::PlayingTab& p) { return p.tab == tab; });
        self->ShowPlaying(false);
      }, CefRefPtr<BrowserWindow>(this), card.tab));
    }
    return true;
  }
  return false;
}

void BrowserWindow::GoToPlaying(int id) {
  if (FindTab(id)) {
    ShowTab(id);
    return;
  }
  for (const auto& [space, parked] : parked_) {
    if (std::none_of(parked.tabs.begin(), parked.tabs.end(), [&](const Tab& tab) { return tab.id == id; })) continue;
    const std::string to = space;  // the switch takes it out of parked_
    SwitchSpace(to, id);
    return;
  }
}

}  // namespace argo
