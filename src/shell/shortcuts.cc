#include "shell/shortcuts.h"

#include <iterator>
#include <map>
#include <sstream>

#include "core/argocore.h"

namespace argo {

namespace {

// Windows virtual-key codes.
constexpr int kKeyTab = 0x09;
constexpr int kKeyPageUp = 0x21;
constexpr int kKeyPageDown = 0x22;
constexpr int kKeyLeft = 0x25;
constexpr int kKeyUp = 0x26;
constexpr int kKeyRight = 0x27;
constexpr int kKeyDown = 0x28;
constexpr int kKeyDelete = 0x2E;
constexpr int kKeyF3 = 0x72;
constexpr int kKeyF5 = 0x74;
constexpr int kKeyF6 = 0x75;
constexpr int kKeyF11 = 0x7A;
constexpr int kKeyF12 = 0x7B;
constexpr int kKeyNumpad0 = 0x60;
constexpr int kKeyNumpadAdd = 0x6B;
constexpr int kKeyNumpadSubtract = 0x6D;
constexpr int kKeyPlus = 0xBB;   // VK_OEM_PLUS, the = and + key
constexpr int kKeyMinus = 0xBD;  // VK_OEM_MINUS
constexpr int kKeyComma = 0xBC;  // VK_OEM_COMMA
constexpr int kKeyPeriod = 0xBE;  // VK_OEM_PERIOD
constexpr int kKeyBacktick = 0xC0;  // VK_OEM_3, the ` and ~ key on US keyboards

struct Keys {
  int command;
  int key;
  bool shift, ctrl, alt;
};
// The keys Argo comes with.
constexpr Keys kDefaults[] = {
    {kCommandNewTab, 'T', false, true, false},
    {kCommandReopenClosedTab, 'T', true, true, false},
    {kCommandCloseTab, 'W', false, true, false},
    // New Window and Close Window, the Mac's ⌘N and ⇧⌘W.
    {kCommandNewWindow, 'N', false, true, false},
    // New Incognito Window, the Mac's ⇧⌘N.
    {kCommandNewIncognitoWindow, 'N', true, true, false},
    {kCommandCloseWindow, 'W', true, true, false},
    {kCommandFocusAddress, 'L', false, true, false},
    {kCommandFocusAddress, 'K', false, true, false},
    {kCommandFocusAddress, kKeyF6, false, false, false},  // as Windows browsers have it
    // A Peek's Open as Tab, the Mac's Open Little Arc or Peek in (⌘O).
    {kCommandExpandPeek, 'O', false, true, false},
    {kCommandReload, 'R', false, true, false},
    {kCommandReload, kKeyF5, false, false, false},
    // Stop Loading, the Mac's ⌘.
    {kCommandStopLoading, kKeyPeriod, false, true, false},
    {kCommandBack, kKeyLeft, false, false, true},
    {kCommandForward, kKeyRight, false, false, true},
    // Next Recent Tab and Previous Recent Tab, the Mac's ⌃Tab and ⌃⇧Tab.
    {kCommandNextRecentTab, kKeyTab, false, true, false},
    {kCommandPreviousRecentTab, kKeyTab, true, true, false},
    // Next and Previous Recent Tab in All Spaces, the Mac's ⌃⌥Tab and ⌃⌥⇧Tab: Ctrl+Alt+Tab
    // is Windows' own window switcher, so Ctrl+` here.
    {kCommandNextRecentTabAllSpaces, kKeyBacktick, false, true, false},
    {kCommandPreviousRecentTabAllSpaces, kKeyBacktick, true, true, false},
    // Next Tab and Previous Tab, the Mac's ⌥⌘↓ and ⌥⌘↑, and Ctrl+Page Down and
    // Ctrl+Page Up as Windows browsers have them.
    {kCommandNextTab, kKeyDown, false, true, true},
    {kCommandPreviousTab, kKeyUp, false, true, true},
    {kCommandNextTab, kKeyPageDown, false, true, false},
    {kCommandPreviousTab, kKeyPageUp, false, true, false},
    // Find in page: the Mac's ⌘F, ⌘G and ⇧⌘G, and F3 as Windows apps have it.
    {kCommandFind, 'F', false, true, false},
    {kCommandFindNext, 'G', false, true, false},
    {kCommandFindPrevious, 'G', true, true, false},
    {kCommandFindNext, kKeyF3, false, false, false},
    {kCommandFindPrevious, kKeyF3, true, false, false},
    // The Mac's ⌘=, ⇧⌘= (⌘+), ⌘- and ⌘0, and the number pad's.
    {kCommandZoomIn, kKeyPlus, false, true, false},
    {kCommandZoomIn, kKeyPlus, true, true, false},
    {kCommandZoomIn, kKeyNumpadAdd, false, true, false},
    {kCommandZoomOut, kKeyMinus, false, true, false},
    {kCommandZoomOut, kKeyNumpadSubtract, false, true, false},
    {kCommandResetZoom, '0', false, true, false},
    {kCommandResetZoom, kKeyNumpad0, false, true, false},
    // View Downloads…: the Mac's ⇧⌘J, and Ctrl+J as Windows browsers have it.
    {kCommandViewDownloads, 'J', true, true, false},
    {kCommandViewDownloads, 'J', false, true, false},
    // The Mac's ⌥⌘→ and ⌥⌘←, Next and Previous Space.
    {kCommandNextSpace, kKeyRight, false, true, true},
    {kCommandPreviousSpace, kKeyLeft, false, true, true},
    // Copy URL, the Mac's ⇧⌘C.
    {kCommandCopyURL, 'C', true, true, false},
    // Copy URL as Markdown, the Mac's ⌥⇧⌘C.
    {kCommandCopyURLMarkdown, 'C', true, true, true},
    // View History, the Mac's ⌘Y, and Ctrl+H as Windows browsers have it.
    {kCommandViewHistory, 'Y', false, true, false},
    {kCommandViewHistory, 'H', false, true, false},
    // Clear Browsing Data…, the Mac's ⇧⌘⌫, as Windows browsers have it too.
    {kCommandClearHistory, kKeyDelete, true, true, false},
    // Settings…, the Mac's ⌘,.
    {kCommandSettings, kKeyComma, false, true, false},
    // Paste and Go, the Mac's ⌥⌘V.
    {kCommandPasteAndGo, 'V', false, true, true},
    // Add Split View and Close this Split Pane, the Mac's ⌃⇧= and ⌃⇧- (Alt for the Mac's
    // Control, as for Go to Space: Ctrl+Shift+= is Zoom In).
    {kCommandAddSplitView, kKeyPlus, true, false, true},
    {kCommandCloseSplitPane, kKeyMinus, true, false, true},
    // New Little Window, the Mac's ⌥⌘N.
    {kCommandNewLittleWindow, 'N', false, true, true},
    // Developer Tools, JavaScript Console and Inspect Elements, the Mac's ⌥⌘I, ⌥⌘J and ⌥⌘C (Ctrl+Shift+J is View
    // Downloads and Ctrl+Shift+C Copy URL, as on the Mac), and F12 as Windows browsers have it.
    {kCommandDevTools, kKeyF12, false, false, false},
    {kCommandDevTools, 'I', false, true, true},
    {kCommandJsConsole, 'J', false, true, true},
    {kCommandInspectElement, 'C', false, true, true},
    // Open Library…, the Mac's ⇧⌘L.
    {kCommandOpenLibrary, 'L', true, true, false},
    // Toggle Developer Mode for this Site, the Mac's ⌃D (Ctrl+Shift+D: Alt+D is Windows browsers' address field).
    {kCommandToggleDeveloperMode, 'D', true, true, false},
    // Enter Full Screen, the Mac's ⌃⌘F, as Windows browsers have it.
    {kCommandFullScreen, kKeyF11, false, false, false},
    // Print…, the Mac's ⌘P.
    {kCommandPrint, 'P', false, true, false},
    // Argo's menu, where Windows browsers have it.
    {kCommandMenu, 'F', false, false, true},
    // Site Controls, the Mac's ⌘E.
    {kCommandSiteControls, 'E', false, true, false},
    // Capture Part of the Page, the Mac's Capture… (⇧⌘2).
    {kCommandCapturePage, '2', true, true, false},
    // Argo Proof's Check This Draft and Fix Selected Text, the Mac's ⌥⇧P and ⌥⇧R.
    {kCommandProofCheck, 'P', true, false, true},
    {kCommandProofRewrite, 'R', true, false, true},
    // Save Page As, the Mac's ⇧⌘S.
    {kCommandSavePageAs, 'S', true, true, false},
    // Hide Sidebar, the Mac's ⌘S.
    {kCommandToggleSidebar, 'S', false, true, false},
    // Go to Tab 1 to 8 and the last tab, the Mac's ⌘1 to ⌘9 (Ctrl+1 to 9 in
    // Windows browsers too), and Go to Space 1 to 9, the Mac's ⌃1 to ⌃9 (Alt here:
    // Ctrl is taken, and Ctrl+Alt is AltGr, which types characters).
    {kCommandTab1 + 0, '1', false, true, false},
    {kCommandTab1 + 1, '2', false, true, false},
    {kCommandTab1 + 2, '3', false, true, false},
    {kCommandTab1 + 3, '4', false, true, false},
    {kCommandTab1 + 4, '5', false, true, false},
    {kCommandTab1 + 5, '6', false, true, false},
    {kCommandTab1 + 6, '7', false, true, false},
    {kCommandTab1 + 7, '8', false, true, false},
    {kCommandTab1 + 8, '9', false, true, false},
    {kCommandSpace1 + 0, '1', false, false, true},
    {kCommandSpace1 + 1, '2', false, false, true},
    {kCommandSpace1 + 2, '3', false, false, true},
    {kCommandSpace1 + 3, '4', false, false, true},
    {kCommandSpace1 + 4, '5', false, false, true},
    {kCommandSpace1 + 5, '6', false, false, true},
    {kCommandSpace1 + 6, '7', false, false, true},
    {kCommandSpace1 + 7, '8', false, false, true},
    {kCommandSpace1 + 8, '9', false, false, true},
    // Move Tab to Space 1 to 9: the Mac's ⌃⌘1–9 is Go to Space's keys with ⌘, here Go to Space's Alt with Ctrl.
    {kCommandMoveTabToSpace1 + 0, '1', false, true, true},
    {kCommandMoveTabToSpace1 + 1, '2', false, true, true},
    {kCommandMoveTabToSpace1 + 2, '3', false, true, true},
    {kCommandMoveTabToSpace1 + 3, '4', false, true, true},
    {kCommandMoveTabToSpace1 + 4, '5', false, true, true},
    {kCommandMoveTabToSpace1 + 5, '6', false, true, true},
    {kCommandMoveTabToSpace1 + 6, '7', false, true, true},
    {kCommandMoveTabToSpace1 + 7, '8', false, true, true},
    {kCommandMoveTabToSpace1 + 8, '9', false, true, true},
};

struct Name {
  int command;
  const char* id;
  const char* name;
};
// The Mac's ids and names (KeyBindings.swift), and Windows' own for what the Mac doesn't have. An id the bar has too
// is the same command there.
constexpr Name kNames[] = {
    {kCommandNewTab, "newTab", "New Tab"},
    {kCommandCloseTab, "closeTab", "Close Tab"},
    {kCommandReopenClosedTab, "reopenClosedTab", "Restore Last Closed Tab"},
    {kCommandNewWindow, "newWindow", "New Window"},
    {kCommandNewIncognitoWindow, "newIncognitoWindow", "New Incognito Window"},
    {kCommandNewLittleWindow, "newLittleWindow", "New Little Window"},
    {kCommandCloseWindow, "closeWindow", "Close Window"},
    {kCommandFocusAddress, "commandCenter", "Command Center"},
    {kCommandExpandPeek, "expandPeek", "Open Peek as Tab"},
    {kCommandReload, "reload", "Refresh the Page"},
    {kCommandStopLoading, "stop", "Stop Loading"},
    {kCommandBack, "goBack", "Go Back"},
    {kCommandForward, "goForward", "Go Forward"},
    {kCommandNextRecentTab, "recentTab", "Next Recent Tab"},
    {kCommandPreviousRecentTab, "recentTabBackward", "Previous Recent Tab"},
    {kCommandNextRecentTabAllSpaces, "recentTabAllSpaces", "Next Recent Tab in All Spaces"},
    {kCommandPreviousRecentTabAllSpaces, "recentTabAllSpacesBackward", "Previous Recent Tab in All Spaces"},
    {kCommandNextTab, "nextTab", "Next Tab"},
    {kCommandPreviousTab, "previousTab", "Previous Tab"},
    {kCommandFind, "find", "Find\xE2\x80\xA6"},
    {kCommandFindNext, "findNext", "Find Next"},
    {kCommandFindPrevious, "findPrevious", "Find Previous"},
    {kCommandZoomIn, "zoomIn", "Zoom In"},
    {kCommandZoomOut, "zoomOut", "Zoom Out"},
    {kCommandResetZoom, "resetZoom", "Zoom to Actual Size"},
    {kCommandViewDownloads, "viewDownloads", "View Downloads\xE2\x80\xA6"},
    {kCommandNextSpace, "nextSpace", "Next Space"},
    {kCommandPreviousSpace, "previousSpace", "Previous Space"},
    {kCommandCopyURL, "copyURL", "Copy URL"},
    {kCommandCopyURLMarkdown, "copyURLMarkdown", "Copy URL as Markdown"},
    {kCommandViewHistory, "viewHistory", "View History"},
    {kCommandClearHistory, "clearBrowsingData", "Clear Browsing Data\xE2\x80\xA6"},
    {kCommandSettings, "settings", "Settings\xE2\x80\xA6"},
    {kCommandPasteAndGo, "pasteAndGo", "Paste and Go"},
    {kCommandAddSplitView, "addSplitView", "Add Split View"},
    {kCommandCloseSplitPane, "closeSplitPane", "Close this Split Pane"},
    {kCommandDevTools, "devTools", "Developer Tools"},
    {kCommandJsConsole, "jsConsole", "JavaScript Console"},
    {kCommandInspectElement, "inspectElement", "Inspect Elements"},
    {kCommandOpenLibrary, "openLibrary", "Open Library\xE2\x80\xA6"},
    {kCommandToggleDeveloperMode, "toggleDeveloperMode", "Toggle Developer Mode for this Site"},
    {kCommandFullScreen, "toggleFullScreen", "Enter / Exit Full Screen"},
    {kCommandPrint, "print", "Print"},
    {kCommandMenu, "argoMenu", "Open the Menu"},
    {kCommandSiteControls, "siteControls", "Site Controls"},
    {kCommandCapturePage, "capturePage", "Capture Part of the Page"},
    {kCommandProofCheck, "proofCheck", "Check This Draft"},
    {kCommandProofRewrite, "proofRewrite", "Fix Selected Text"},
    {kCommandSavePageAs, "savePageAs", "Save Page As"},
    {kCommandToggleSidebar, "toggleSidebar", "Hide Sidebar"},
};

struct Active {
  bool loaded = false;
  std::vector<Shortcut> list;
  std::map<std::string, std::vector<std::string>> caps;
};

Active& Current() {
  static Active active;
  return active;
}

struct Action {
  int command;
  std::string id;
  std::string name;
};

const std::vector<Action>& Actions() {
  static const std::vector<Action> actions = [] {
    std::vector<Action> made;
    for (const Name& name : kNames) made.push_back({name.command, name.id, name.name});
    for (int n = 1; n <= 9; ++n) {
      const std::string number = std::to_string(n);
      made.push_back({kCommandTab1 + n - 1, "item" + number, n == 9 ? "Go to Last Tab" : "Go to Tab " + number});
      made.push_back({kCommandSpace1 + n - 1, "space" + number, "Go to Space " + number});
      made.push_back({kCommandMoveTabToSpace1 + n - 1, "moveTabToSpace" + number, "Move Tab to Space " + number});
    }
    return made;
  }();
  return actions;
}

std::vector<std::string> Split(const std::string& text, char at) {
  std::vector<std::string> parts;
  std::stringstream stream(text);
  std::string part;
  while (std::getline(stream, part, at)) parts.push_back(part);
  return parts;
}

int Number(const std::string& text) {
  int number = 0;
  for (const char c : text) {
    if (c < '0' || c > '9' || number > 1000) return 0;
    number = number * 10 + (c - '0');
  }
  return number;
}

}  // namespace

const std::string& ShortcutActions() {
  static const std::string lines = [] {
    std::string text;
    for (const Action& action : Actions()) {
      std::string keys;
      for (const Keys& d : kDefaults) {
        if (d.command != action.command) continue;
        const int modifiers = (d.ctrl ? 1 : 0) | (d.shift ? 2 : 0) | (d.alt ? 4 : 0);
        keys += (keys.empty() ? "" : " ") + std::to_string(modifiers) + "," + std::to_string(d.key);
      }
      text += action.id + "\t" + action.name + "\t" + keys + "\n";
    }
    return text;
  }();
  return lines;
}

void ReloadShortcuts() {
  Active active;
  active.loaded = true;
  // "id<TAB>modifiers,key ...<TAB>1 when websites come first<TAB>the first keys' caps, | between them" to a line.
  for (const std::string& line : Split(core::ShortcutLines(ShortcutActions()), '\n')) {
    const std::vector<std::string> parts = Split(line, '\t');
    if (parts.size() < 4) continue;
    int command = 0;
    for (const Action& action : Actions()) {
      if (action.id == parts[0]) command = action.command;
    }
    for (const std::string& press : Split(parts[1], ' ')) {
      const std::vector<std::string> numbers = Split(press, ',');
      if (numbers.size() != 2) continue;
      const int modifiers = Number(numbers[0]);
      active.list.push_back({command, parts[0], Number(numbers[1]), (modifiers & 2) != 0, (modifiers & 1) != 0,
                             (modifiers & 4) != 0, parts[2] == "1"});
    }
    active.caps[parts[0]] = Split(parts[3], '|');
  }
  // Without ArgoCore, the ones Argo comes with.
  if (active.list.empty()) {
    for (const Keys& d : kDefaults) {
      for (const Action& action : Actions()) {
        if (action.command == d.command) active.list.push_back({d.command, action.id, d.key, d.shift, d.ctrl, d.alt, false});
      }
    }
  }
  Current() = std::move(active);
}

const std::vector<Shortcut>& Shortcuts() {
  if (!Current().loaded) ReloadShortcuts();
  return Current().list;
}

std::vector<std::string> ShortcutCaps(const std::string& id) {
  Shortcuts();
  const auto found = Current().caps.find(id);
  return found == Current().caps.end() ? std::vector<std::string>() : found->second;
}

std::string ShortcutHint(const std::string& id) {
  std::string keys;
  for (const std::string& cap : ShortcutCaps(id)) keys += (keys.empty() ? "" : "+") + cap;
  return keys.empty() ? keys : " (" + keys + ")";
}

bool AltGrShared(const Shortcut& shortcut) {
  const int key = shortcut.key;
  const bool types = (key >= '0' && key <= '9') || (key >= 'A' && key <= 'Z') || (key >= 0xBA && key <= 0xC0) ||
                     (key >= 0xDB && key <= 0xDE);
  return shortcut.ctrl && shortcut.alt && types;
}

}  // namespace argo
