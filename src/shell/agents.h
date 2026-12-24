// Agents in Argo (the Mac's MCP server): agents on this PC work in the person's tabs. ArgoCoreC's Agents decides and
// speaks the protocol on threads of its own; this does what only the shell can for it: the pipe, the question whether
// an agent may, the tabs (agent_tabs.cc), a page's DevTools calls and events, the pill and the Agents page.
#pragma once

#include <string>

#include "include/cef_base.h"

namespace argo {

// Once, when Argo has started. Nothing listens until the person has turned agents on.
void StartAgents(bool checking);
// When Argo's message loop has ended: nothing more is asked of the shell.
void StopAgents();
// The Agents page, at the right of `beside`. `token`: the page's changes name it.
void OpenAgentsPage(const std::string& token, const CefRect& beside);
// Take Over, on the pill or with Ctrl+.: the agent at work is disconnected. False when none is.
bool TakeOverFromAgent();
// What a page tells its agents: it went to `url`, it has closed.
void AgentPageAddress(int browser_id, const std::string& url);
void AgentPageClosed(int browser_id);
// An agent's own right click opens no menu over the person's screen.
bool AgentHoldsMenu(int browser_id);
// A key an agent pressed in a page, which no person did: it is the page's alone, never a shortcut of Argo's.
bool IsAgentKey(CefEventHandle os_event);

}  // namespace argo
