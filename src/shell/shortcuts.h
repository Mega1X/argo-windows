// The browser window's keyboard shortcuts: the ones Argo comes with, as Settings > Shortcuts changed them
// (shortcuts.json, which ArgoCore reads).
#pragma once

#include <string>
#include <vector>

namespace argo {

// Keyboard commands (CefWindow::SetAccelerator).
enum Command {
  kCommandNewTab = 1,
  kCommandCloseTab,
  kCommandFocusAddress,
  kCommandExpandPeek,
  kCommandReload,
  kCommandBack,
  kCommandForward,
  kCommandNextTab,
  kCommandPreviousTab,
  kCommandReopenClosedTab,
  kCommandFind,
  kCommandFindNext,
  kCommandFindPrevious,
  kCommandZoomIn,
  kCommandZoomOut,
  kCommandResetZoom,
  kCommandViewDownloads,
  kCommandNextSpace,
  kCommandPreviousSpace,
  kCommandCopyURL,
  kCommandToggleSidebar,
  kCommandViewHistory,
  kCommandClearHistory,
  kCommandPasteAndGo,
  kCommandCopyURLMarkdown,
  kCommandSettings,
  kCommandNewWindow,
  kCommandNewIncognitoWindow,
  kCommandCloseWindow,
  kCommandAddSplitView,
  kCommandCloseSplitPane,
  kCommandSavePageAs,
  kCommandStopLoading,
  kCommandNextRecentTab,
  kCommandPreviousRecentTab,
  kCommandNextRecentTabAllSpaces,
  kCommandPreviousRecentTabAllSpaces,
  kCommandNewLittleWindow,
  kCommandDevTools,
  kCommandJsConsole,
  kCommandInspectElement,
  kCommandOpenLibrary,
  kCommandToggleDeveloperMode,
  kCommandSiteControls,
  kCommandCapturePage,
  kCommandProofCheck,
  kCommandProofRewrite,
  kCommandFullScreen,
  kCommandPrint,
  kCommandMenu,
  kCommandTab1 = 100,    // Go to Tab 1 to 8, and 9 the last tab: kCommandTab1 + 0 to 8
  kCommandSpace1 = 120,  // Go to Space 1 to 9
  kCommandMoveTabToSpace1 = 140,  // Move Tab to Space 1 to 9
};

// One press the window answers to. While a page has focus, those the window has no high priority for come through
// BrowserWindow::OnPreKeyEvent (SetShortcuts).
struct Shortcut {
  int command = 0;  // 0: `id` is a command of the bar that has no Command
  std::string id;   // the action's id, the Mac's where it has one
  int key = 0;      // a Windows virtual-key code, which CEF uses on every platform
  bool shift = false;
  bool ctrl = false;
  bool alt = false;
  bool websites = false;  // the page has these keys first
};

// The shortcuts in use, read the first time.
const std::vector<Shortcut>& Shortcuts();
// Reads them again, after a change.
void ReloadShortcuts();
// The actions with the keys they come with, for core::ShortcutLines and its neighbours.
const std::string& ShortcutActions();
// The first keys of an action as key caps, {"Ctrl", "T"}; empty when it has none.
std::vector<std::string> ShortcutCaps(const std::string& id);
// The same for a tooltip: " (Ctrl+T)", or nothing.
std::string ShortcutHint(const std::string& id);
// Ctrl+Alt with a key that AltGr types a character with on some keyboards (AltGr+N is ń, AltGr+C ć, AltGr+7 { on a
// German keyboard): never before the focused field, and not while AltGr is down.
bool AltGrShared(const Shortcut& shortcut);

}  // namespace argo
