#include "shell/agents.h"

#include <atomic>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <utility>

#if defined(_WIN32)
#include <windows.h>
#endif

#include "core/argocore.h"
#include "core/profile.h"
#include "core/start_page.h"
#include "include/base/cef_callback.h"
#include "include/base/cef_logging.h"
#include "include/cef_devtools_message_observer.h"
#include "include/cef_parser.h"
#include "include/cef_task.h"
#include "include/cef_values.h"
#include "include/wrapper/cef_closure_task.h"
#include "include/wrapper/cef_helpers.h"
#include "shell/agent_pill.h"
#include "shell/agent_pipe.h"
#include "shell/boost_window.h"
#include "shell/browser_window.h"
#include "shell/sign_in_warning.h"

namespace argo {

namespace {

std::atomic<bool> g_over{false};
bool g_checking = false;
std::string g_pipe;

#define AGENT_TRACE(msg)                                       \
  do {                                                         \
    if (g_checking) LOG(WARNING) << "check: agents: " << msg;  \
  } while (false)

// The Agents page: asked for, and open once the server has sent what it shows.
struct PageAsked {
  std::string token;
  CefRect beside;
};
std::optional<PageAsked> g_page_asked;

std::string Json(CefRefPtr<CefDictionaryValue> values) {
  CefRefPtr<CefValue> value = CefValue::Create();
  value->SetDictionary(values);
  return CefWriteJSON(value, JSON_WRITER_DEFAULT).ToString();
}

std::string Problem(const std::string& text, const char* key = "problem") {
  CefRefPtr<CefDictionaryValue> values = CefDictionaryValue::Create();
  values->SetString(key, text);
  return Json(values);
}

// ---- A page's DevTools ----------------------------------------------------------

// The agents' own ear on a page: the answers to their calls, and its events while they ask for them.
class PageLink : public CefDevToolsMessageObserver {
 public:
  explicit PageLink(int page) : page_(page) {}

  void Listen(bool on) { events_ = on; }

  void Call(CefRefPtr<CefBrowser> browser, long long request, const std::string& method,
            CefRefPtr<CefDictionaryValue> params) {
    // The browser process answers some calls before the call that sends them returns.
    sending_ = true;
    const int id = browser->GetHost()->ExecuteDevToolsMethod(0, method, params);
    sending_ = false;
    auto early = std::exchange(early_, {});
    if (!id) {
      core::AnswerAgents(request, false, Problem("Chromium refused " + method + ".", "message"));
    } else if (const auto found = early.find(id); found != early.end()) {
      core::AnswerAgents(request, found->second.first, found->second.second);
    } else {
      waiting_[id] = request;
    }
  }

  // The page is gone, or its process: nothing asked of it is answered any more.
  void Fail() {
    for (const auto& [id, request] : std::exchange(waiting_, {})) {
      core::AnswerAgents(request, false, Problem("The page has closed.", "message"));
    }
  }

  void OnDevToolsMethodResult(CefRefPtr<CefBrowser> browser, int message_id, bool success, const void* result,
                              size_t result_size) override {
    const auto found = waiting_.find(message_id);
    if (found == waiting_.end() && !sending_) return;  // a call of Argo's own
    std::string text(static_cast<const char*>(result), result_size);
    if (text.empty()) text = "{}";
    if (found == waiting_.end()) {
      early_[message_id] = {success, std::move(text)};
      return;
    }
    const long long request = found->second;
    waiting_.erase(found);
    core::AnswerAgents(request, success, text);
  }

  void OnDevToolsEvent(CefRefPtr<CefBrowser> browser, const CefString& method, const void* params,
                       size_t params_size) override {
    if (events_) core::AgentsPageEvent(page_, method.ToString(), std::string(static_cast<const char*>(params), params_size));
  }

  void OnDevToolsAgentDetached(CefRefPtr<CefBrowser> browser) override { Fail(); }

 private:
  const int page_;
  bool events_ = false;
  bool sending_ = false;
  std::map<int, long long> waiting_;                   // by message: the agents' request
  std::map<int, std::pair<bool, std::string>> early_;  // answered while sending
  IMPLEMENT_REFCOUNTING(PageLink);
};

struct Page {
  CefRefPtr<PageLink> link;
  CefRefPtr<CefRegistration> registration;
  bool holds_menu = false;
};

std::map<int, Page>& Pages() {
  static std::map<int, Page> pages;
  return pages;
}

// The page's link, made the first time an agent works in it.
Page* LinkTo(int id) {
  if (const auto found = Pages().find(id); found != Pages().end()) return &found->second;
  CefRefPtr<CefBrowser> browser = BrowserWindow::AgentBrowser(id);
  if (!browser) return nullptr;
  Page page;
  page.link = new PageLink(id);
  page.registration = browser->GetHost()->AddDevToolsMessageObserver(page.link);
  return &Pages().emplace(id, std::move(page)).first->second;
}

void CallPage(long long request, CefRefPtr<CefDictionaryValue> asked) {
  const int id = asked->GetInt("page");
  CefRefPtr<CefBrowser> browser = BrowserWindow::AgentBrowser(id);
  Page* page = browser ? LinkTo(id) : nullptr;
  if (!page) {
    core::AnswerAgents(request, false, Problem("The page has closed.", "message"));
    return;
  }
  // Settings and Argo's other pages change Argo itself: the person may have opened one in the agent's tab.
  if (core::IsBuiltInPage(browser->GetMainFrame()->GetURL().ToString())) {
    core::AnswerAgents(request, false, Problem("Argo\xE2\x80\x99s own pages are closed to agents.", "message"));
    return;
  }
  CefRefPtr<CefDictionaryValue> params = asked->GetDictionary("params");
  page->link->Call(browser, request, asked->GetString("method").ToString(),
                   params ? params->Copy(false) : CefDictionaryValue::Create());
}

// ---- What the server asks -------------------------------------------------------

void Approve(long long request, CefRefPtr<CefDictionaryValue> asked) {
  CefRefPtr<CefWindow> window = BrowserWindow::AgentWindow();
  if (!window) {
    core::AnswerAgents(request, false, "{}");
    return;
  }
  // A line a sentence: CEF's labels don't wrap.
  std::string detail = asked->GetString("detail").ToString();
  for (size_t at = 0; (at = detail.find(". ", at)) != std::string::npos; ++at) detail[at + 1] = '\n';
  SignInWarning::Ask(window, asked->GetString("title").ToString(), detail, "Allow", "Don\xE2\x80\x99t Allow", g_checking,
                     [request](std::optional<bool> allow) {
                       AGENT_TRACE((!allow ? "closed unanswered" : *allow ? "allowed" : "not allowed"));
                       CefRefPtr<CefDictionaryValue> answer = CefDictionaryValue::Create();
                       if (allow) answer->SetBool("allow", *allow);
                       core::AnswerAgents(request, allow.has_value(), Json(answer));
                     });
  AGENT_TRACE("asks: " << asked->GetString("title").ToString());
}

void Listen(bool on) {
  if (!on) {
    AgentPipe::Stop();
    core::ChangeAgents("listening", "");
    AGENT_TRACE("closed");
    return;
  }
  const std::string problem = AgentPipe::Start(g_pipe, {core::AgentConnected, core::AgentSaid, core::AgentLeft});
  if (!problem.empty()) LOG(WARNING) << "agents: not listening: " << problem;
  AGENT_TRACE((problem.empty() ? "listening on " + g_pipe : problem));
  core::ChangeAgents("listening", problem);
}

void PageState(const std::string& state) {
  if (g_page_asked) {
    const PageAsked asked = *std::exchange(g_page_asked, std::nullopt);
    BoostWindow::Open("Agents in Argo", core::AgentsPageUrl(state, asked.token), asked.token, asked.beside,
                      [](const std::string& key, const std::string& value) {
                        AGENT_TRACE("page: " << key << "=" << core::TextFromHex(value));
                        core::ChangeAgents(key, core::TextFromHex(value));
                      });
    AGENT_TRACE("page open");
    return;
  }
  // JSON is a JavaScript value as it is.
  BoostWindow::Run("window.argoAgents&&argoAgents(" + state + ")");
}

void Do(std::string op, long long id, std::string json) {
  CEF_REQUIRE_UI_THREAD();
  if (g_over) return;
  if (op == "state") {
    PageState(json);
    return;
  }
  CefRefPtr<CefValue> parsed = CefParseJSON(json, JSON_PARSER_RFC);
  CefRefPtr<CefDictionaryValue> asked =
      parsed && parsed->GetType() == VTYPE_DICTIONARY ? parsed->GetDictionary() : CefDictionaryValue::Create();
  if (op == "cdp") {
    CallPage(id, asked);
  } else if (op == "events") {
    if (Page* page = LinkTo(static_cast<int>(id))) page->link->Listen(asked->GetBool("on"));
  } else if (op == "menu") {
    if (Page* page = LinkTo(static_cast<int>(id))) page->holds_menu = asked->GetBool("quiet");
  } else if (op == "listen") {
    Listen(asked->GetBool("on"));
  } else if (op == "pill") {
    const std::string text = asked->GetString("text").ToString();
    AGENT_TRACE("pill: " << text);
    if (text.empty()) {
      AgentPill::Hide();
    } else {
      AgentPill::Show(BrowserWindow::AgentWindow(asked->GetString("tab").ToString()), text);
    }
  } else if (op == "log") {
    AGENT_TRACE(asked->GetString("text").ToString());
  } else if (op == "approve") {
    Approve(id, asked);
  } else {
    // The tabs: an answer, or nothing for a tab that isn't there.
    CefRefPtr<CefDictionaryValue> answer = BrowserWindow::AgentTabs(op, asked);
    core::AnswerAgents(id, answer != nullptr, answer ? Json(answer) : "{}");
  }
}

// On any of the server's threads.
void Told(const char* op, long long id, const char* json) {
  if (g_over) return;
  const std::string what = op ? op : "", text = json ? json : "";
  // A client's lines go straight to its pipe, in their order.
  if (what == "line") {
    AgentPipe::Send(id, text);
  } else if (what == "close") {
    AgentPipe::Close(id);
  } else {
    CefPostTask(TID_UI, base::BindOnce(&Do, what, id, text));
  }
}

// The bridge, beside argo.exe.
std::string BridgePath() {
#if defined(_WIN32)
  wchar_t path[MAX_PATH];
  const DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
  if (!length || length >= MAX_PATH) return "argo-mcp.exe";
  return core::PathToUtf8(std::filesystem::path(std::wstring(path, length)).parent_path() / "argo-mcp.exe");
#else
  return "argo-mcp";
#endif
}

}  // namespace

void StartAgents(bool checking) {
  CEF_REQUIRE_UI_THREAD();
  g_checking = checking;
  g_pipe = AgentPipe::NameFor(core::PathToUtf8(core::DataFolder()));
  if (!core::StartAgents(BridgePath(), g_pipe, &Told)) AGENT_TRACE("no ArgoCore");
}

void StopAgents() {
  g_over = true;
  AgentPipe::Stop();
  Pages().clear();
}

void OpenAgentsPage(const std::string& token, const CefRect& beside) {
  CEF_REQUIRE_UI_THREAD();
  g_page_asked = PageAsked{token, beside};
  core::ChangeAgents("page", "");
}

bool TakeOverFromAgent() {
  if (!AgentPill::Shown()) return false;
  AGENT_TRACE("taken over");
  AgentPill::Hide();
  core::ChangeAgents("stop", "");
  return true;
}

void AgentPageAddress(int browser_id, const std::string& url) {
  if (Pages().count(browser_id)) core::AgentsPageEvent(browser_id, "Argo.address", url);
}

void AgentPageClosed(int browser_id) {
  const auto found = Pages().find(browser_id);
  if (found == Pages().end()) return;
  Page page = found->second;
  Pages().erase(found);
  page.link->Fail();
  core::AgentsPageEvent(browser_id, "Argo.closed", "");
}

bool AgentHoldsMenu(int browser_id) {
  const auto found = Pages().find(browser_id);
  return found != Pages().end() && found->second.holds_menu;
}

bool IsAgentKey(CefEventHandle os_event) {
#if defined(_WIN32)
  // A pressed key comes with Windows' message; one from DevTools has none.
  return !os_event || os_event->message == 0;
#else
  return !os_event;
#endif
}

}  // namespace argo
