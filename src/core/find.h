// Find in page: what the find bar says, as the Mac's does (FindBarView).
#pragma once

#include <optional>
#include <string>

namespace argo::core {

// The find bar's size and how far it sits in from the page's top right
// corner, as the Mac's (ArgoMetrics.findBarSize, findBarInset).
inline constexpr int kFindBarWidth = 300;
inline constexpr int kFindBarHeight = 38;
inline constexpr int kFindBarInset = 10;

// The count beside the field: "2/7" (the shown match, of how many), "0/0" when
// nothing matches, and nothing while there is no text or the page hasn't
// answered yet (`matches` empty).
std::string FindCountText(const std::string& query, std::optional<int> matches, int active);

// Use Selection to Find (the Mac's Edit ▸ Find): the page's selected text, without the
// spaces and line breaks around it, becomes what the bar finds. Nothing for none.
std::string SelectionToFind(const std::string& selected);

// What asks the page for its selection, and Jump to Selection's script (the Mac's
// PageCommands.jumpToSelection): the selection's start scrolled to the middle.
inline constexpr const char* kSelectionScript = "getSelection().toString()";
inline constexpr const char* kJumpToSelectionScript =
    "(()=>{const s=getSelection();if(!s.rangeCount)return;const n=s.getRangeAt(0).startContainer;"
    "(n.nodeType===1?n:n.parentElement)?.scrollIntoView({block:'center'});})()";

}  // namespace argo::core
