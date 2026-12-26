#include "shell/site_controls.h"

#include <algorithm>

#include "shell/app_icon.h"
#include "shell/window_fit.h"
#include "include/base/cef_callback.h"
#include "include/base/cef_logging.h"
#include "include/cef_task.h"
#include "include/views/cef_box_layout.h"
#include "include/wrapper/cef_closure_task.h"
#include "include/wrapper/cef_helpers.h"

namespace argo {

namespace {

constexpr int kKeyEscape = 0x1B;
constexpr int kClose = 1;
constexpr int kFirstId = 1000;
constexpr int kWidth = 320;
constexpr int kEdge = 12;                         // from the window's top left, over the sidebar's address field
constexpr cef_color_t kSheet = 0xFFFFFFFF;
constexpr cef_color_t kRows = 0xFFF3F4F6;         // a section's plate
constexpr cef_color_t kInk = 0xFF111827;          // Ink
constexpr cef_color_t kSecondary = 0xFF4B5563;    // secondary words
constexpr cef_color_t kAegean = 0xFF1F4E79;       // Aegean: an action, a switch that is on
constexpr cef_color_t kDeepSea = 0xFF1E5C55;      // Deep Sea: a secure connection
constexpr cef_color_t kOxblood = 0xFF7A2E2E;      // Oxblood: a connection that isn't

// The sheet open now, for CloseOpen: one at a time.
SiteControls* g_open = nullptr;

// Words that do nothing when pressed.
CefRefPtr<CefLabelButton> Words(CefRefPtr<CefButtonDelegate> delegate, const std::string& text, cef_color_t color,
                                const char* font) {
  CefRefPtr<CefLabelButton> words = CefLabelButton::CreateLabelButton(delegate, text);
  words->SetEnabledTextColors(color);
  words->SetFontList(font);
  words->SetInkDropEnabled(false);
  words->SetFocusable(false);
  words->SetAccessibleName(text);
  return words;
}

}  // namespace

// static
void SiteControls::Open(CefRefPtr<CefWindow> parent, SiteControlsActions actions, bool checking) {
  CEF_REQUIRE_UI_THREAD();
  if (!parent || !actions.view) return;
  CloseOpen();
  CefWindow::CreateTopLevelWindow(new SiteControls(parent, std::move(actions), checking));
}

// static
void SiteControls::CloseOpen() {
  if (g_open && g_open->window_) g_open->window_->Close();
}

CefRefPtr<CefLabelButton> SiteControls::Button(const std::string& text, const std::string& name, const char* font,
                                               cef_color_t color, Act act, const std::string& id) {
  CefRefPtr<CefLabelButton> button = CefLabelButton::CreateLabelButton(this, text);
  button->SetFontList(font);
  button->SetEnabledTextColors(color);
  button->SetAccessibleName(name);
  button->SetTooltipText(name);
  button->SetID(kFirstId + static_cast<int>(pressables_.size()));
  pressables_.push_back({act, id});
  buttons_.push_back(button);
  return button;
}

CefRefPtr<CefPanel> SiteControls::Section(const std::string& title) {
  body_->AddChildView(Words(this, title, kInk, "Segoe UI, Bold 14px"));
  CefRefPtr<CefPanel> plate = CefPanel::CreatePanel(nullptr);
  CefBoxLayoutSettings column;
  column.horizontal = false;
  column.inside_border_insets = {4, 6, 4, 6};
  column.between_child_spacing = 2;
  column.cross_axis_alignment = CEF_AXIS_ALIGNMENT_STRETCH;
  plate->SetToBoxLayout(column);
  plate->SetBackgroundColor(kRows);
  body_->AddChildView(plate);
  return plate;
}

void SiteControls::Fill(const std::string& focus) {
  body_->RemoveAllChildViews();
  pressables_.clear();
  buttons_.clear();
  shown_ = actions_.view();
  CefRefPtr<CefLabelButton> focused;
  std::string log = shown_.title + ":";

  body_->AddChildView(Words(this, shown_.title, kInk, "Segoe UI, Bold 18px"));

  // The four actions, two to a row: their names don't fit side by side.
  CefRefPtr<CefPanel> actions = CefPanel::CreatePanel(nullptr);
  CefBoxLayoutSettings lines;
  lines.horizontal = false;
  lines.between_child_spacing = 2;
  lines.cross_axis_alignment = CEF_AXIS_ALIGNMENT_STRETCH;
  actions->SetToBoxLayout(lines);
  actions->SetBackgroundColor(kSheet);
  CefRefPtr<CefPanel> pair;
  CefRefPtr<CefBoxLayout> pair_layout;
  for (const auto& [id, label] : shown_.actions) {
    if (!pair || pair->GetChildViewCount() == 2) {
      pair = CefPanel::CreatePanel(nullptr);
      CefBoxLayoutSettings line;
      line.horizontal = true;
      line.between_child_spacing = 4;
      pair_layout = pair->SetToBoxLayout(line);
      pair->SetBackgroundColor(kSheet);
      actions->AddChildView(pair);
    }
    CefRefPtr<CefLabelButton> button = Button(label, label, "Segoe UI, Semi-Bold 12px", kAegean, Act::kRun, id);
    button->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_LEFT);
    pair->AddChildView(button);
    pair_layout->SetFlexForView(button, 1);
    if (id == focus) focused = button;
    log += " " + id;
  }
  body_->AddChildView(actions);

  if (!shown_.boosts.empty()) {
    CefRefPtr<CefPanel> plate = Section("Boosts");
    log += ";";
    for (const core::BoostRow& boost : shown_.boosts) {
      CefRefPtr<CefPanel> row = CefPanel::CreatePanel(nullptr);
      CefBoxLayoutSettings across;
      across.horizontal = true;
      across.cross_axis_alignment = CEF_AXIS_ALIGNMENT_CENTER;
      CefRefPtr<CefBoxLayout> layout = row->SetToBoxLayout(across);
      row->SetBackgroundColor(kRows);
      CefRefPtr<CefLabelButton> name = Button(boost.name, boost.name + (boost.enabled ? ", enabled" : ", disabled"),
                                              "Segoe UI, Semi-Bold 13px", kInk, Act::kBoost, boost.id);
      row->AddChildView(name);
      layout->SetFlexForView(name, 1);
      row->AddChildView(Words(this, boost.enabled ? "Enabled" : "Disabled", boost.enabled ? kAegean : kSecondary,
                              "Segoe UI, 12px"));
      row->AddChildView(Button("Edit", "Edit " + boost.name, "Segoe UI, 12px", kAegean, Act::kEditBoost, boost.id));
      plate->AddChildView(row);
      if (boost.id == focus) focused = name;
      log += " boost " + boost.name + "=" + (boost.enabled ? "on" : "off");
    }
  }

  if (!shown_.rows.empty()) {
    CefRefPtr<CefPanel> plate = Section("Settings");
    log += ";";
    for (const core::SiteSwitch& setting : shown_.rows) {
      CefRefPtr<CefPanel> row = CefPanel::CreatePanel(nullptr);
      CefBoxLayoutSettings across;
      across.horizontal = true;
      across.cross_axis_alignment = CEF_AXIS_ALIGNMENT_CENTER;
      CefRefPtr<CefBoxLayout> layout = row->SetToBoxLayout(across);
      row->SetBackgroundColor(kRows);
      CefRefPtr<CefLabelButton> title = Button(setting.title, setting.title + ", " + setting.subtitle,
                                               "Segoe UI, Semi-Bold 13px", kInk, Act::kSwitch, setting.key);
      row->AddChildView(title);
      layout->SetFlexForView(title, 1);
      row->AddChildView(Words(this, setting.subtitle, setting.on ? kAegean : kSecondary, "Segoe UI, 12px"));
      plate->AddChildView(row);
      if (setting.key == focus) focused = title;
      log += " " + setting.key + "=" + (setting.on ? "on" : "off");
    }
  }

  // The connection, and More.
  CefRefPtr<CefPanel> footer = CefPanel::CreatePanel(nullptr);
  CefBoxLayoutSettings bottom;
  bottom.horizontal = true;
  bottom.cross_axis_alignment = CEF_AXIS_ALIGNMENT_CENTER;
  CefRefPtr<CefBoxLayout> footer_layout = footer->SetToBoxLayout(bottom);
  footer->SetBackgroundColor(kSheet);
  CefRefPtr<CefLabelButton> connection = Words(this, shown_.secure ? "Connection is secure" : "Connection isn\xE2\x80\x99t secure",
                                               shown_.secure ? kDeepSea : kOxblood, "Segoe UI, 12px");
  footer->AddChildView(connection);
  footer_layout->SetFlexForView(connection, 1);
  more_ = CefMenuButton::CreateMenuButton(this, "More");
  more_->SetFontList("Segoe UI, Semi-Bold 12px");
  more_->SetEnabledTextColors(kAegean);
  more_->SetAccessibleName("More");
  more_->SetTooltipText("More");
  footer->AddChildView(more_);
  body_->AddChildView(footer);
  log += std::string("; ") + (shown_.secure ? "secure" : "not secure") + "; more";
  for (const auto& [id, label] : shown_.more) log += " " + id;

  // A switch keeps the keys after its press; on opening, the first switch has them (else the first action).
  if (!focused) {
    for (size_t b = 0; b < pressables_.size(); ++b) {
      if (pressables_[b].act == Act::kSwitch) {
        focused = buttons_[b];
        break;
      }
    }
  }
  if (!focused && !buttons_.empty()) focused = buttons_.front();
  if (window_) {
    window_->Layout();
    FitWindow(window_, kWidth, 300, "site controls", checking_);
  }
  if (focused) focused->RequestFocus();
  if (checking_) LOG(WARNING) << "check: site controls " << log;
}

void SiteControls::OnWindowCreated(CefRefPtr<CefWindow> window) {
  SetArgoIcon(window);
  window_ = window;
  g_open = this;
  window->SetTitle("Site Controls");
  CefBoxLayoutSettings column;
  column.horizontal = false;
  column.inside_border_insets = {16, 16, 14, 16};
  column.cross_axis_alignment = CEF_AXIS_ALIGNMENT_STRETCH;
  window->SetToBoxLayout(column);
  window->SetBackgroundColor(kSheet);
  body_ = CefPanel::CreatePanel(nullptr);
  CefBoxLayoutSettings stack;
  stack.horizontal = false;
  stack.between_child_spacing = 10;
  stack.cross_axis_alignment = CEF_AXIS_ALIGNMENT_STRETCH;
  body_->SetToBoxLayout(stack);
  body_->SetBackgroundColor(kSheet);
  window->AddChildView(body_);
  window->SetAccelerator(kClose, kKeyEscape, false, false, false, false);

  // Over the window's top left, where the sidebar's address field is, as the Mac's popover hangs from it.
  const CefRect parent = parent_ ? parent_->GetBoundsInScreen() : CefRect(0, 0, 0, 0);
  window->SetBounds(CefRect(parent.x + kEdge, parent.y + kEdge * 4, kWidth, 300));
  window->Show();
  Fill(std::string());
}

void SiteControls::OnWindowDestroyed(CefRefPtr<CefWindow> window) {
  if (checking_) LOG(WARNING) << "check: site controls closed";
  if (g_open == this) g_open = nullptr;
  window_ = nullptr;
  parent_ = nullptr;
  body_ = nullptr;
  more_ = nullptr;
  buttons_.clear();
}

bool SiteControls::OnAccelerator(CefRefPtr<CefWindow> window, int command_id) {
  if (command_id != kClose) return false;
  window->Close();
  return true;
}

void SiteControls::Refill(const std::string& focus) {
  // After the press is done with: the button pressed is among the views Fill takes away, and a view removed inside
  // its own press left the sheet without its keys (Escape no longer closed it).
  CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<SiteControls> self, std::string focus) {
    if (self->window_) self->Fill(focus);
  }, CefRefPtr<SiteControls>(this), focus));
}

void SiteControls::CloseThen(std::function<void()> then) {
  if (window_) window_->Close();
  // After the sheet has gone, so the window takes the keys back first.
  CefPostTask(TID_UI, base::BindOnce([](std::function<void()> f) { f(); }, std::move(then)));
}

void SiteControls::OnButtonPressed(CefRefPtr<CefButton> button) {
  const int at = button->GetID() - kFirstId;
  if (at < 0 || static_cast<size_t>(at) >= pressables_.size()) return;
  const Pressable pressed = pressables_[at];
  switch (pressed.act) {
    case Act::kRun:
      if (checking_) LOG(WARNING) << "check: site controls: run " << pressed.id;
      CloseThen([run = actions_.run, id = pressed.id]() { run(id); });
      return;
    case Act::kSwitch:
      if (checking_) LOG(WARNING) << "check: site controls: switch " << pressed.id;
      actions_.toggle(pressed.id);
      Refill(pressed.id);
      return;
    case Act::kBoost:
      for (const core::BoostRow& boost : shown_.boosts) {
        if (boost.id != pressed.id) continue;
        if (checking_) LOG(WARNING) << "check: site controls: boost " << boost.name << (boost.enabled ? " off" : " on");
        actions_.toggle_boost(boost);
        break;
      }
      Refill(pressed.id);
      return;
    case Act::kEditBoost:
      CloseThen([edit = actions_.edit_boost, id = pressed.id]() { edit(id); });
      return;
  }
}

void SiteControls::OnMenuButtonPressed(CefRefPtr<CefMenuButton> menu_button, const CefPoint& screen_point,
                                       CefRefPtr<CefMenuButtonPressedLock> button_pressed_lock) {
  CefRefPtr<CefMenuModel> model = CefMenuModel::CreateMenuModel(this);
  std::string listed;
  for (size_t i = 0; i < shown_.more.size(); ++i) {
    const std::string& label = shown_.more[i].second;
    // The Mac's separators: after the cookies, and before the last item.
    if (i > 0 && (shown_.more[i - 1].first == "clearCookies" || i + 1 == shown_.more.size())) model->AddSeparator();
    model->AddItem(static_cast<int>(i) + 1, label);
    listed += (listed.empty() ? "" : ", ") + label;
  }
  if (checking_) LOG(WARNING) << "check: site controls: more menu " << listed;
  menu_button->ShowMenu(model, screen_point, CEF_MENU_ANCHOR_TOPRIGHT);
}

void SiteControls::ExecuteCommand(CefRefPtr<CefMenuModel> menu_model, int command_id, cef_event_flags_t event_flags) {
  if (command_id < 1 || command_id > static_cast<int>(shown_.more.size())) return;
  const std::string id = shown_.more[command_id - 1].first;
  if (checking_) LOG(WARNING) << "check: site controls: more " << id;
  CloseThen([run = actions_.run, id]() { run(id); });
}

}  // namespace argo
