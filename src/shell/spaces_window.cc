#include "shell/spaces_window.h"

#include "shell/app_icon.h"
#include "shell/window_fit.h"
#include <algorithm>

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
constexpr int kWidth = 440;
constexpr cef_color_t kSheet = 0xFFFFFFFF;
constexpr cef_color_t kRows = 0xFFF3F4F6;       // the rows' plate
constexpr cef_color_t kInk = 0xFF111827;        // Ink
constexpr cef_color_t kSecondary = 0xFF4B5563;  // secondary words
constexpr cef_color_t kAegean = 0xFF1F4E79;     // Aegean
constexpr cef_color_t kOxblood = 0xFF7A2E2E;    // Oxblood, Delete

std::string TabCount(size_t n) { return n == 1 ? "1 tab" : std::to_string(n) + " tabs"; }

}  // namespace

// static
void SpacesWindow::Open(CefRefPtr<CefWindow> parent, SpacesWindowActions actions, bool checking) {
  CEF_REQUIRE_UI_THREAD();
  if (!parent || !actions.spaces) return;
  CefWindow::CreateTopLevelWindow(new SpacesWindow(parent, std::move(actions), checking));
}

CefRefPtr<CefLabelButton> SpacesWindow::Button(const std::string& text, const std::string& name, const char* font,
                                               cef_color_t color, Act act, const std::string& space, int index) {
  CefRefPtr<CefLabelButton> button = CefLabelButton::CreateLabelButton(this, text);
  button->SetFontList(font);
  button->SetEnabledTextColors(color);
  button->SetAccessibleName(name);
  button->SetTooltipText(name);
  button->SetID(kFirstId + static_cast<int>(pressables_.size()));
  pressables_.push_back({act, space, index});
  buttons_.push_back(button);
  return button;
}

void SpacesWindow::Fill(const std::string& focus, Act act) {
  rows_->RemoveAllChildViews();
  pressables_.clear();
  buttons_.clear();
  const std::vector<core::SpaceInfo> spaces = actions_.spaces();
  const std::string shown = actions_.shown ? actions_.shown() : std::string();
  CefRefPtr<CefLabelButton> focused;
  std::string order;
  for (size_t i = 0; i < spaces.size(); ++i) {
    const core::SpaceInfo& space = spaces[i];
    const int index = static_cast<int>(i);
    CefRefPtr<CefPanel> row = ColoredPanel(kRows);
    CefBoxLayoutSettings line;
    line.horizontal = true;
    line.cross_axis_alignment = CEF_AXIS_ALIGNMENT_CENTER;
    line.between_child_spacing = 4;
    CefRefPtr<CefBoxLayout> layout = row->SetToBoxLayout(line);
    // The icon as the sidebar shows it: an emoji, else the symbol's (an emoji too).
    const std::string icon = space.emoji.empty() ? space.glyph : space.emoji;
    CefRefPtr<CefLabelButton> mark = CefLabelButton::CreateLabelButton(this, icon.empty() ? std::string(" ") : icon);
    mark->SetFontList("Segoe UI Emoji, 14px");
    mark->SetEnabledTextColors(kSecondary);
    mark->SetFocusable(false);
    mark->SetInkDropEnabled(false);
    row->AddChildView(mark);
    const std::string title = space.title + (space.id == shown ? "  \xE2\x80\xA2" : "");
    CefRefPtr<CefLabelButton> name =
        Button(title, "Open " + space.title, "Segoe UI, Semi-Bold 13px", kInk, Act::kOpen, space.id, index);
    row->AddChildView(name);
    layout->SetFlexForView(name, 1);
    CefRefPtr<CefLabelButton> count = CefLabelButton::CreateLabelButton(this, TabCount(core::SpaceTabs(space.id).size()));
    count->SetFontList("Segoe UI, 12px");
    count->SetEnabledTextColors(kSecondary);
    count->SetFocusable(false);
    count->SetInkDropEnabled(false);
    row->AddChildView(count);
    CefRefPtr<CefLabelButton> earlier =
        Button("\xE2\x86\x91", "Move " + space.title + " up", "Segoe UI, 13px", kAegean, Act::kEarlier, space.id, index);
    earlier->SetEnabled(i > 0);
    row->AddChildView(earlier);
    CefRefPtr<CefLabelButton> later = Button("\xE2\x86\x93", "Move " + space.title + " down", "Segoe UI, 13px", kAegean,
                                             Act::kLater, space.id, index);
    later->SetEnabled(i + 1 < spaces.size());
    row->AddChildView(later);
    row->AddChildView(Button("Edit", "Edit " + space.title, "Segoe UI, 13px", kAegean, Act::kEdit, space.id, index));
    CefRefPtr<CefLabelButton> remove =
        Button("Delete", "Delete " + space.title, "Segoe UI, 13px", kOxblood, Act::kDelete, space.id, index);
    remove->SetEnabled(spaces.size() > 1);
    row->AddChildView(remove);
    rows_->AddChildView(row);
    order += (order.empty() ? "" : ", ") + space.title;
    if (space.id == focus) {
      // The same button again, or the name once it can't move further that way.
      const Act wanted = (act == Act::kEarlier && i == 0) || (act == Act::kLater && i + 1 == spaces.size()) ? Act::kOpen : act;
      for (size_t b = 0; b < pressables_.size(); ++b) {
        if (pressables_[b].space == space.id && pressables_[b].act == wanted) focused = buttons_[b];
      }
    }
  }
  if (!focused && !buttons_.empty()) focused = buttons_.front();
  if (window_) {
    window_->Layout();
    FitWindow(window_, kWidth, 200, "manage spaces", checking_);
  }
  if (focused) focused->RequestFocus();
  if (checking_) LOG(WARNING) << "check: manage spaces: " << order;
}

void SpacesWindow::OnWindowCreated(CefRefPtr<CefWindow> window) {
  SetArgoIcon(window);
  window_ = window;
  window->SetTitle("Manage Spaces");
  CefBoxLayoutSettings column;
  column.horizontal = false;
  column.inside_border_insets = {22, 22, 18, 22};
  column.between_child_spacing = 12;
  column.cross_axis_alignment = CEF_AXIS_ALIGNMENT_STRETCH;
  window->SetToBoxLayout(column);
  window->SetBackgroundColor(kSheet);

  CefRefPtr<CefLabelButton> heading = CefLabelButton::CreateLabelButton(this, "Spaces");
  heading->SetFontList("Segoe UI, Bold 18px");
  heading->SetEnabledTextColors(kInk);
  heading->SetFocusable(false);
  heading->SetInkDropEnabled(false);
  window->AddChildView(heading);

  rows_ = ColoredPanel(kRows);
  CefBoxLayoutSettings list;
  list.horizontal = false;
  list.inside_border_insets = {4, 8, 4, 8};
  list.between_child_spacing = 2;
  list.cross_axis_alignment = CEF_AXIS_ALIGNMENT_STRETCH;
  rows_->SetToBoxLayout(list);
  window->AddChildView(rows_);

  CefRefPtr<CefPanel> buttons = ColoredPanel(kSheet);
  CefBoxLayoutSettings line;
  line.horizontal = true;
  line.main_axis_alignment = CEF_AXIS_ALIGNMENT_END;
  line.between_child_spacing = 12;
  buttons->SetToBoxLayout(line);
  add_ = CefLabelButton::CreateLabelButton(this, "New Space");
  add_->SetFontList("Segoe UI, Semi-Bold 13px");
  add_->SetEnabledTextColors(kSecondary);
  done_ = CefLabelButton::CreateLabelButton(this, "Done");
  done_->SetFontList("Segoe UI, Semi-Bold 13px");
  done_->SetEnabledTextColors(kAegean);
  buttons->AddChildView(add_);
  buttons->AddChildView(done_);
  window->AddChildView(buttons);

  window->SetAccelerator(kClose, kKeyEscape, false, false, false, false);
  CenterInFront(window, CefSize(kWidth, 200));
  window->Show();
  Fill(actions_.shown ? actions_.shown() : std::string(), Act::kOpen);
  CenterInFront(window, window->GetSize());
}

void SpacesWindow::OnThemeChanged(CefRefPtr<CefView> view) {
  KeepSheetColor(view, kSheet);
}

void SpacesWindow::OnWindowDestroyed(CefRefPtr<CefWindow> window) {
  if (checking_) LOG(WARNING) << "check: manage spaces closed";
  window_ = nullptr;
  parent_ = nullptr;
  rows_ = nullptr;
  add_ = nullptr;
  done_ = nullptr;
  buttons_.clear();
}

bool SpacesWindow::OnAccelerator(CefRefPtr<CefWindow> window, int command_id) {
  if (command_id != kClose) return false;
  window->Close();
  return true;
}

void SpacesWindow::CloseThen(std::function<void()> then) {
  if (window_) window_->Close();
  // After the sheet has gone, so the window takes the keys back first.
  CefPostTask(TID_UI, base::BindOnce([](std::function<void()> f) { f(); }, std::move(then)));
}

void SpacesWindow::OnButtonPressed(CefRefPtr<CefButton> button) {
  if (done_ && button->IsSame(done_)) {
    if (window_) window_->Close();
    return;
  }
  if (add_ && button->IsSame(add_)) {
    if (checking_) LOG(WARNING) << "check: manage spaces: new space";
    CloseThen(actions_.add);
    return;
  }
  const int at = button->GetID() - kFirstId;
  if (at < 0 || static_cast<size_t>(at) >= pressables_.size()) return;
  const Pressable pressed = pressables_[at];
  switch (pressed.act) {
    case Act::kEarlier:
    case Act::kLater: {
      const int to = pressed.index + (pressed.act == Act::kEarlier ? -1 : 1);
      if (checking_) LOG(WARNING) << "check: manage spaces: moved to " << to + 1;
      // After the press is over: the rows are made anew, and the pressed button goes with them.
      CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<SpacesWindow> self, Pressable pressed, int to) {
        if (!self->window_) return;
        self->actions_.move(pressed.space, to);
        self->Fill(pressed.space, pressed.act);
      }, CefRefPtr<SpacesWindow>(this), pressed, to));
      return;
    }
    case Act::kOpen:
      if (checking_) LOG(WARNING) << "check: manage spaces: open " << pressed.index + 1;
      CloseThen([open = actions_.open, space = pressed.space]() { open(space); });
      return;
    case Act::kEdit:
      CloseThen([edit = actions_.edit, space = pressed.space]() { edit(space); });
      return;
    case Act::kDelete:
      CloseThen([remove = actions_.remove, space = pressed.space]() { remove(space); });
      return;
  }
}

}  // namespace argo
