// Argo Speak in the window (the Mac's ArgoSpeak): the key, the field, argo-speak.exe, the capsule and Settings ▸ Speak.
// What it decides comes from ArgoCore (WindowsSpeak, with the Mac's SpeakKeyMachine, SpeakFieldFilter and SpeakTidy).
#include "shell/speak.h"

#include <cmath>
#include <cstdlib>
#include <mutex>
#include <random>
#include <sstream>
#include <thread>
#include <utility>

#include "include/base/cef_callback.h"
#include "include/cef_parser.h"
#include "include/cef_task.h"
#include "include/wrapper/cef_closure_task.h"
#include "include/wrapper/cef_helpers.h"
#include "shell/browser_window.h"
#include "core/profile.h"
#include "shell/clipboard.h"

#if defined(_WIN32)
#include <windows.h>
#endif

#define CHECK_TRACE(msg)                               \
  do {                                                 \
    if (checking_) LOG(WARNING) << "check: " << msg;   \
  } while (false)
#define CHECK_TRACE_OF(window, msg)                              \
  do {                                                           \
    if ((window)->checking_) LOG(WARNING) << "check: " << msg;   \
  } while (false)

namespace argo {

namespace {

constexpr int kKeyEscape = 0x1B;
constexpr int kKeySpace = 0x20;
constexpr int kKeyShift = 0x10;
constexpr int kKeyControl = 0x11;
constexpr int kKeyAlt = 0x12;
constexpr int kKeyLeftControl = 0xA2;
constexpr int kKeyRightControl = 0xA3;
// The model's size, as the Mac pins it (argo-speak.exe checks its digest before each use).
constexpr std::uintmax_t kModelBytes = 77'704'715;

#if defined(_WIN32)
void OnUi(std::function<void()> task) {
  CefPostTask(TID_UI, base::BindOnce([](std::function<void()> f) { f(); }, std::move(task)));
}
#endif

void OnUiLater(int milliseconds, std::function<void()> task) {
  CefPostDelayedTask(TID_UI, base::BindOnce([](std::function<void()> f) { f(); }, std::move(task)), milliseconds);
}

std::string Utf8(const std::u16string& text) { return CefString(text).ToString(); }

// The right Ctrl key down without the left one (AltGr is left Ctrl with right Alt, so it never counts).
bool RightControlAlone() { return KeyHeld(kKeyRightControl) && !KeyHeld(kKeyLeftControl); }

#if defined(_WIN32)
std::wstring ExeFolder() {
  wchar_t path[MAX_PATH];
  const DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
  std::wstring folder(path, length);
  const size_t slash = folder.find_last_of(L"\\/");
  return slash == std::wstring::npos ? std::wstring() : folder.substr(0, slash);
}

std::wstring Quoted(const std::wstring& argument) {
  std::wstring out = L"\"";
  size_t slashes = 0;
  for (wchar_t c : argument) {
    if (c == L'\\') {
      ++slashes;
      continue;
    }
    if (c == L'"') {
      out.append(slashes * 2 + 1, L'\\');
    } else {
      out.append(slashes, L'\\');
    }
    slashes = 0;
    out += c;
  }
  out.append(slashes * 2, L'\\');
  return out + L"\"";
}
#endif

// Settings ▸ Speak's model, for every window.
struct ModelState {
  bool downloading = false;
  bool failed = false;
  double progress = 0;
  int step = -1;  // the download's tenth last shown on Settings
  std::string error;
  std::shared_ptr<SpeakProcess> download;
};

ModelState& Model() {
  static ModelState state;
  return state;
}

// The model's state on disk: its size is checked here, its digest by argo-speak.exe.
std::string ModelOnDisk() {
  std::error_code error;
  const std::filesystem::path file = SpeakModelFile();
  if (!std::filesystem::exists(file, error)) return "missing";
  return std::filesystem::file_size(file, error) == kModelBytes && !error ? "ready" : "bad";
}

}  // namespace

std::filesystem::path SpeakModelFile() { return core::DataFolder() / "SpeakModels" / "ggml-tiny.en.bin"; }

SpeakModel SpeakModelNow() {
  const ModelState& model = Model();
  return {model.downloading ? "downloading" : model.failed ? "failed" : ModelOnDisk(), model.progress};
}

// ---- argo-speak.exe -----------------------------------------------------------

struct SpeakProcess::Pipes {
  std::mutex lock;
  bool killed = false;
#if defined(_WIN32)
  HANDLE process = nullptr;
  HANDLE input = nullptr;
  ~Pipes() {
    if (input) CloseHandle(input);
    if (process) CloseHandle(process);
  }
#endif
};

// static
std::shared_ptr<SpeakProcess> SpeakProcess::Start(const std::vector<std::wstring>& arguments,
                                                  std::function<void(const std::string&)> said,
                                                  std::function<void()> ended) {
#if defined(_WIN32)
  const std::wstring exe = ExeFolder() + L"\\argo-speak.exe";
  if (GetFileAttributesW(exe.c_str()) == INVALID_FILE_ATTRIBUTES) return nullptr;
  std::wstring command = Quoted(exe);
  for (const std::wstring& argument : arguments) command += L" " + Quoted(argument);
  SECURITY_ATTRIBUTES inherit{sizeof inherit, nullptr, TRUE};
  HANDLE out_read = nullptr, out_write = nullptr, in_read = nullptr, in_write = nullptr;
  if (!CreatePipe(&out_read, &out_write, &inherit, 0)) return nullptr;
  if (!CreatePipe(&in_read, &in_write, &inherit, 0)) {
    CloseHandle(out_read);
    CloseHandle(out_write);
    return nullptr;
  }
  SetHandleInformation(out_read, HANDLE_FLAG_INHERIT, 0);
  SetHandleInformation(in_write, HANDLE_FLAG_INHERIT, 0);
  HANDLE nothing = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_EXISTING, 0,
                               nullptr);
  STARTUPINFOW startup{};
  startup.cb = sizeof startup;
  startup.dwFlags = STARTF_USESTDHANDLES;
  startup.hStdInput = in_read;
  startup.hStdOutput = out_write;
  startup.hStdError = nothing;
  PROCESS_INFORMATION process{};
  const BOOL started = CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
                                      ExeFolder().c_str(), &startup, &process);
  CloseHandle(out_write);
  CloseHandle(in_read);
  if (nothing != INVALID_HANDLE_VALUE) CloseHandle(nothing);
  if (!started) {
    CloseHandle(out_read);
    CloseHandle(in_write);
    return nullptr;
  }
  CloseHandle(process.hThread);
  std::shared_ptr<SpeakProcess> run(new SpeakProcess());
  run->pipes_ = std::make_shared<Pipes>();
  run->pipes_->process = process.hProcess;
  run->pipes_->input = in_write;
  std::shared_ptr<Pipes> pipes = run->pipes_;
  std::thread([pipes, out_read, said, ended]() {
    std::string pending;
    char buffer[4096];
    DWORD got = 0;
    while (ReadFile(out_read, buffer, sizeof buffer, &got, nullptr) && got) {
      pending.append(buffer, got);
      size_t newline;
      while ((newline = pending.find('\n')) != std::string::npos) {
        std::string line = pending.substr(0, newline);
        pending.erase(0, newline + 1);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (!line.empty()) OnUi([said, line]() { said(line); });
      }
    }
    CloseHandle(out_read);
    {
      std::lock_guard<std::mutex> lock(pipes->lock);
      if (pipes->process) WaitForSingleObject(pipes->process, 5000);
    }
    OnUi([ended]() { ended(); });
  }).detach();
  return run;
#else
  (void)arguments;
  (void)said;
  (void)ended;
  return nullptr;
#endif
}

SpeakProcess::~SpeakProcess() { Kill(); }

void SpeakProcess::Send(const std::string& line) {
  if (!pipes_) return;
#if defined(_WIN32)
  std::lock_guard<std::mutex> lock(pipes_->lock);
  if (pipes_->killed || !pipes_->input) return;
  const std::string text = line + "\n";
  DWORD wrote = 0;
  WriteFile(pipes_->input, text.data(), static_cast<DWORD>(text.size()), &wrote, nullptr);
#else
  (void)line;
#endif
}

void SpeakProcess::Kill() {
  if (!pipes_) return;
  std::lock_guard<std::mutex> lock(pipes_->lock);
  if (pipes_->killed) return;
  pipes_->killed = true;
#if defined(_WIN32)
  // The recording lives only in its memory, so it goes with it.
  if (pipes_->process) TerminateProcess(pipes_->process, 1);
  if (pipes_->input) {
    CloseHandle(pipes_->input);
    pipes_->input = nullptr;
  }
#endif
}

// ---- The capsule's page -------------------------------------------------------

bool SpeakReadoutPage::OnConsoleMessage(CefRefPtr<CefBrowser> browser, cef_log_severity_t level,
                                        const CefString& message, const CefString& source, int line) {
  const std::string text = message.ToString();
  if (text.size() <= mark_.size() + 1 || text.compare(0, mark_.size() + 1, mark_ + " ") != 0) return true;
  if (said_) said_(text.substr(mark_.size() + 1));
  return true;
}

void SpeakReadoutPage::OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int http_status_code) {
  if (frame->IsMain() && loaded_) loaded_();
}

bool SpeakReadoutPage::OnPreKeyEvent(CefRefPtr<CefBrowser> browser, const CefKeyEvent& event, CefEventHandle os_event,
                                     bool* is_keyboard_shortcut) {
  if (event.type != KEYEVENT_RAWKEYDOWN || !said_ || event.windows_key_code != kKeyEscape) return false;
  said_("cancel");
  return true;
}

// ---- Keys -----------------------------------------------------------------------

bool BrowserWindow::SpeakTakesKey(const CefKeyEvent& event, CefRefPtr<CefBrowser> page) {
  if (event.type != KEYEVENT_RAWKEYDOWN || !window_) return false;
  const int code = event.windows_key_code;
  const bool ctrl = event.modifiers & EVENTFLAG_CONTROL_DOWN;
  const bool shift = event.modifiers & EVENTFLAG_SHIFT_DOWN;
  const bool alt = event.modifiers & EVENTFLAG_ALT_DOWN;
  const bool listening = speak_keys_ == "holding" || speak_keys_ == "toggled";
  if (code == kKeyEscape && (speak_keys_ != "idle" || speak_)) {
    CHECK_TRACE("speak: cancelled");
    SpeakDismiss();
    return true;
  }
  if (code == kKeySpace && ctrl && shift && !alt) {
    // Ctrl+Shift+Space, the Mac's Option-Space: only in a text field.
    if (!listening && !SpeakFieldInFront(page)) return false;
    speak_page_ = page;
    SpeakInput("toggleKey");
    return true;
  }
  if (code == kKeyControl) {
    if (speak_keys_ == "idle" && RightControlAlone() && SpeakFieldInFront(page)) {
      speak_page_ = page;
      SpeakInput("holdKeyDown");
    }
    // Ctrl still works as Ctrl: another key pressed while it waits cancels, and nothing is heard.
    return false;
  }
  if (code == kKeyShift || code == kKeyAlt || code == kKeyLeftControl || code == kKeyRightControl) return false;
  if (speak_keys_ != "idle") SpeakInput("otherKeyDown");
  return false;
}

bool BrowserWindow::SpeakFieldInFront(CefRefPtr<CefBrowser> page) {
  if (!page) return address_ && address_->HasFocus();
  const Tab* tab = FindTab(page);
  return tab && tab->view && core::SpeakAllows(tab->url);
}

void BrowserWindow::SpeakInput(const std::string& input) {
  const core::SpeakStep step = core::SpeakKey(speak_keys_, input);
  speak_keys_ = step.state;
  if (step.action == "wait") {
    const int serial = ++speak_key_serial_;
    CefRefPtr<BrowserWindow> self(this);
    OnUiLater(core::SpeakHoldDelayMs(), [self, serial]() {
      if (self->speak_key_serial_ == serial && self->speak_keys_ == "waiting") self->SpeakInput("waitEnded");
    });
    SpeakWatchKey(serial);
  } else if (step.action == "start") {
    SpeakStart(false);
  } else if (step.action == "finish") {
    SpeakFinish();
  } else if (step.action == "cancel") {
    SpeakDismiss();
  }
}

void BrowserWindow::SpeakWatchKey(int serial) {
  if (speak_key_serial_ != serial || (speak_keys_ != "waiting" && speak_keys_ != "holding")) return;
  if (!KeyHeld(kKeyRightControl)) {
    SpeakInput("holdKeyUp");
    return;
  }
  CefRefPtr<BrowserWindow> self(this);
  OnUiLater(30, [self, serial]() { self->SpeakWatchKey(serial); });
}

// ---- Listening ------------------------------------------------------------------

void BrowserWindow::SpeakDismiss() {
  ++speak_key_serial_;
  speak_keys_ = "idle";
  SpeakEnd();
}

void BrowserWindow::SpeakEnd() {
  if (!speak_) return;
  Speak ended = std::move(*speak_);
  speak_.reset();
  if (!ended.native && ended.browser && ended.world && !ended.token.empty()) {
    // The page's world lets go of the field.
    CefRefPtr<CefDictionaryValue> params = CefDictionaryValue::Create();
    params->SetString("expression", core::SpeakScript("forget", ended.token, std::string()));
    params->SetInt("contextId", ended.world);
    SendDevTools(ended.browser, "Runtime.evaluate", params, [](CefRefPtr<CefDictionaryValue>) {});
  }
  if (ended.process) ended.process->Kill();
  if (ended.page) ended.page->Detach();
  if (ended.overlay) ended.overlay->Destroy();
  if (ended.view) {
    if (CefRefPtr<CefBrowser> browser = ended.view->GetBrowser()) browser->GetHost()->CloseBrowser(true);
  }
  CHECK_TRACE("speak: closed");
}

void BrowserWindow::SpeakStart(bool again) {
  std::string previous;
  CefRefPtr<CefBrowser> page = speak_page_;
  if (again && speak_) {
    if (speak_->native) page = nullptr;
    else {
      previous = speak_->token;
      page = speak_->browser;
    }
  }
  SpeakEnd();
  if (ModelOnDisk() != "ready") {
    CHECK_TRACE("speak: no model");
    ShowNotice(core::SpeakMessage("model"));
    SpeakDismiss();
    return;
  }
  Speak speak;
  speak.serial = ++speak_serial_;
  speak.is_private = incognito_ || stronghold_;
  const int serial = speak.serial;
  if (!page) {
    if (!address_ || !address_->HasFocus()) {
      SpeakDismiss();
      return;
    }
    speak.native = true;
    speak.native_text = address_->GetText().ToString16();
    const CefRange range = address_->GetSelectedRange();
    speak.native_from = std::min<size_t>(range.from, speak.native_text.size());
    speak.native_to = std::min<size_t>(range.to, speak.native_text.size());
    if (speak.native_from > speak.native_to) std::swap(speak.native_from, speak.native_to);
    speak_ = std::move(speak);
    CHECK_TRACE("speak: the address field");
    SpeakBegin(serial);
    return;
  }
  const Tab* tab = FindTab(page);
  if (!tab || !tab->view || !core::SpeakAllows(tab->url)) {
    SpeakDismiss();
    return;
  }
  speak.tab = tab->id;
  speak.url = tab->url;
  speak.browser = page;
  speak_ = std::move(speak);
  // The Mac's scripts run in a world of Argo's own in the top frame, which the page can't see or reach.
  CefRefPtr<BrowserWindow> self(this);
  SendDevTools(page, "Page.getFrameTree", CefDictionaryValue::Create(),
               [self, page, serial, previous](CefRefPtr<CefDictionaryValue> tree) {
    CefRefPtr<CefDictionaryValue> frame_tree = tree ? tree->GetDictionary("frameTree") : nullptr;
    CefRefPtr<CefDictionaryValue> frame = frame_tree ? frame_tree->GetDictionary("frame") : nullptr;
    if (!self->speak_ || self->speak_->serial != serial) return;
    if (!frame) return self->SpeakDismiss();
    CefRefPtr<CefDictionaryValue> world = CefDictionaryValue::Create();
    world->SetString("frameId", frame->GetString("id"));
    world->SetString("worldName", "argo-speak");
    self->SendDevTools(page, "Page.createIsolatedWorld", world,
                       [self, page, serial, previous](CefRefPtr<CefDictionaryValue> made) {
      if (!self->speak_ || self->speak_->serial != serial) return;
      if (!made || made->GetType("executionContextId") != VTYPE_INT) return self->SpeakDismiss();
      self->speak_->world = made->GetInt("executionContextId");
      // Again (Dictate again): only while the last field still has the caret, with its token.
      self->speak_->token = previous;
      self->SpeakScript(previous.empty() ? "capture" : "recapture", std::string(),
                        [self, page, serial](CefRefPtr<CefValue> answer) {
        if (!self->speak_ || self->speak_->serial != serial) return;
        Tab* field_tab = self->FindTab(page);
        if (!answer || answer->GetType() != VTYPE_DICTIONARY || !field_tab || !field_tab->view) {
          // A password, a code, a locked field or none: Speak doesn't type there.
          CHECK_TRACE_OF(self, "speak: no field to type into");
          self->SpeakDismiss();
          return;
        }
        const std::string json = CefWriteJSON(answer, JSON_WRITER_DEFAULT).ToString();
        const CefRect bounds = field_tab->view->GetBounds();
        const double zoom = std::pow(1.2, page->GetHost()->GetZoomLevel());
        const std::optional<core::SpeakTarget> target = core::SpeakTargetFrom(json, zoom, bounds.width, bounds.height);
        if (!target) return self->SpeakDismiss();
        self->speak_->token = target->token;
        self->speak_->place = *target;
        CHECK_TRACE_OF(self, "speak: a field at " << static_cast<int>(target->x) << "," << static_cast<int>(target->y));
        self->SpeakBegin(serial);
      });
    });
  });
}

void BrowserWindow::SpeakBegin(int serial) {
  if (!speak_ || speak_->serial != serial) return;
  const bool listening = speak_keys_ == "holding" || speak_keys_ == "toggled";
  if (!listening || !window_ || (!window_->IsActive() && !checking_) || !SpeakHasFocus()) {
    SpeakDismiss();
    return;
  }
  SpeakShow("idle");
  CefRefPtr<BrowserWindow> self(this);
  // The capsule's page is made in the window, and a new page can take the keys for a moment as it opens: the field
  // gets them back, and is checked once more after that before Speak lets go.
  auto listen = [self, serial](bool valid) {
    if (!self->speak_ || self->speak_->serial != serial) return;
    if (!valid) {
      CHECK_TRACE_OF(self, "speak: the field changed before listening");
      return self->SpeakDismiss();
    }
    // From here the field must keep the caret: watched until Speak closes.
    self->SpeakWatchFocus(serial);
    std::vector<std::wstring> arguments = {L"--listen", SpeakModelFile().wstring()};
    // The website check speaks from a recording of its own, as CI has no microphone.
    if (self->checking_) {
      if (const char* wave = std::getenv("ARGO_TEST_SPEAK_WAV"); wave && *wave) {
        arguments.push_back(L"--wav");
        arguments.push_back(core::PathFromUtf8(wave).wstring());
      }
    }
    self->speak_->process = SpeakProcess::Start(
        arguments, [self, serial](const std::string& line) { self->SpeakHelperSaid(serial, line); },
        [self, serial]() { self->SpeakHelperEnded(serial); });
    if (!self->speak_->process) {
      self->ShowNotice(core::SpeakMessage("helper"));
      self->SpeakDismiss();
    }
  };
  SpeakVerify([self, serial, listen](bool valid) {
    if (!self->speak_ || self->speak_->serial != serial) return;
    if (valid) return listen(true);
    CHECK_TRACE_OF(self, "speak: the page let go of the field as the capsule opened, once more");
    if (self->checking_ && !self->speak_->native && self->speak_->browser && self->speak_->world) {
      // What the website check needs to tell why: the page's focus and the field Speak holds.
      CefRefPtr<CefDictionaryValue> params = CefDictionaryValue::Create();
      params->SetString("expression",
                        "JSON.stringify({focus: document.hasFocus(), active: document.activeElement?.tagName ?? '', "
                        "held: !!window.__argoSpeakTarget})");
      params->SetInt("contextId", self->speak_->world);
      params->SetBool("returnByValue", true);
      self->SendDevTools(self->speak_->browser, "Runtime.evaluate", params,
                         [self](CefRefPtr<CefDictionaryValue> answer) {
        CefRefPtr<CefDictionaryValue> inner = answer ? answer->GetDictionary("result") : nullptr;
        CHECK_TRACE_OF(self, "speak: the page says " << (inner ? inner->GetString("value").ToString() : "nothing"));
      });
    }
    self->SpeakRefocus();
    // The page's blur let go of the field (the Mac's script forgets it on any blur), so the field that has the caret
    // again is taken once more, with a new token, before the check.
    OnUiLater(250, [self, serial, listen]() {
      if (!self->speak_ || self->speak_->serial != serial) return;
      if (self->speak_->native) return self->SpeakVerify(listen);
      self->SpeakScript("capture", std::string(), [self, serial, listen](CefRefPtr<CefValue> answer) {
        if (!self->speak_ || self->speak_->serial != serial) return;
        if (!answer || answer->GetType() != VTYPE_DICTIONARY || !answer->GetDictionary()->HasKey("token")) {
          return listen(false);
        }
        self->speak_->token = answer->GetDictionary()->GetString("token").ToString();
        self->SpeakVerify(listen);
      });
    });
  });
}

void BrowserWindow::SpeakHelperSaid(int serial, const std::string& line) {
  if (!speak_ || speak_->serial != serial) return;
  if (line == "ready") {
    if (speak_->finishing) return;
    speak_->listening = true;
    CHECK_TRACE("speak: listening");
    SpeakShow("listening");
    return;
  }
  if (line.rfind("level ", 0) == 0) {
    if (speak_->listening && speak_->page_loaded && speak_->view) {
      if (CefRefPtr<CefBrowser> capsule = speak_->view->GetBrowser()) {
        const double level = std::atof(line.c_str() + 6);
        std::ostringstream call;
        call << "argoSpeak.level(" << (std::isfinite(level) ? level : 0.0) << ")";
        capsule->GetMainFrame()->ExecuteJavaScript(call.str(), "", 0);
      }
    }
    return;
  }
  if (line.empty() || line[0] != '{' || speak_->answered) return;
  speak_->answered = true;
  // Five minutes full ends the hold as letting go would.
  if (speak_keys_ == "holding" || speak_keys_ == "toggled") {
    ++speak_key_serial_;
    speak_keys_ = "idle";
  }
  const core::SpeakOutcome outcome = core::SpeakOutcomeOf(line);
  if (!outcome.ok) {
    CHECK_TRACE("speak: " << outcome.text);
    ShowNotice(outcome.text);
    SpeakDismiss();
    return;
  }
  CHECK_TRACE("speak: heard " << outcome.text);
  SpeakDeliver(outcome.text);
}

void BrowserWindow::SpeakHelperEnded(int serial) {
  if (!speak_ || speak_->serial != serial || speak_->answered) return;
  // argo-speak.exe stopped without a word.
  CHECK_TRACE("speak: argo-speak.exe stopped");
  if (speak_->listening || speak_->finishing) ShowNotice(core::SpeakMessage("inference"));
  SpeakDismiss();
}

void BrowserWindow::SpeakFinish() {
  if (!speak_ || !speak_->process) {
    SpeakDismiss();
    return;
  }
  speak_->listening = false;
  speak_->finishing = true;
  SpeakShow("thinking");
  speak_->process->Send("stop");
  CHECK_TRACE("speak: finishing");
  // Whisper gets its 90 seconds, and a little more to say so.
  const int serial = speak_->serial;
  CefRefPtr<BrowserWindow> self(this);
  OnUiLater(100000, [self, serial]() {
    if (!self->speak_ || self->speak_->serial != serial || self->speak_->answered) return;
    self->ShowNotice(core::SpeakMessage("deadline"));
    self->SpeakDismiss();
  });
}

// ---- Typing ---------------------------------------------------------------------

void BrowserWindow::SpeakDeliver(const std::string& heard) {
  if (!speak_ || speak_->delivered) return;
  speak_->delivered = true;
  speak_->finishing = false;
  if (speak_->process) speak_->process.reset();
  const std::string spoken = core::Trim(heard);
  if (spoken.empty() || !SpeakHasFocus()) {
    SpeakDismiss();
    return;
  }
  const std::string words = core::SpeakTidy(spoken, speak_->is_private);
  if (words.empty()) {
    SpeakDismiss();
    return;
  }
  const int serial = speak_->serial;
  CefRefPtr<BrowserWindow> self(this);
  SpeakVerify([self, serial, words, spoken](bool valid) {
    if (!self->speak_ || self->speak_->serial != serial) return;
    if (!valid) {
      CHECK_TRACE_OF(self, "speak: the field changed while listening");
      return self->SpeakDismiss();
    }
    if (self->speak_->native) {
      Speak& s = *self->speak_;
      const std::u16string now = self->address_->GetText().ToString16();
      const CefRange range = self->address_->GetSelectedRange();
      size_t from = std::min<size_t>(range.from, now.size()), to = std::min<size_t>(range.to, now.size());
      if (from > to) std::swap(from, to);
      // The Mac's rule: only into the text and the selection it had when listening began.
      if (now != s.native_text || from != s.native_from || to != s.native_to) return self->SpeakDismiss();
      const std::string before = from > 0 ? Utf8(now.substr(from - 1, 1)) : std::string();
      const std::string piece = core::SpeakPiece(words, before);
      const std::u16string piece16 = CefString(piece).ToString16();
      const std::u16string expected = now.substr(0, from) + piece16 + now.substr(to);
      self->address_->InsertOrReplaceText(piece);
      if (self->address_->GetText().ToString16() != expected) return self->SpeakDismiss();
      s.native_after = expected;
      s.inserted_from = from;
      s.inserted_to = from + piece16.size();
      s.inserted_space = piece != words;
      self->SpeakInserted(words, spoken, true);
      return;
    }
    self->SpeakScript("insert", words, [self, serial, words, spoken](CefRefPtr<CefValue> receipt) {
      if (!self->speak_ || self->speak_->serial != serial) return;
      if (!receipt || receipt->GetType() != VTYPE_DICTIONARY) {
        CHECK_TRACE_OF(self, "speak: the page didn't take the words");
        return self->SpeakDismiss();
      }
      CefRefPtr<CefDictionaryValue> answer = receipt->GetDictionary();
      self->SpeakInserted(words, spoken,
                          answer->GetType("reversible") == VTYPE_BOOL && answer->GetBool("reversible"));
    });
  });
}

void BrowserWindow::SpeakInserted(const std::string& words, const std::string& spoken, bool reversible) {
  if (!speak_) return;
  speak_->can_restore = spoken != words && reversible;
  speak_->original = speak_->can_restore ? spoken : std::string();
  speak_->words = words;
  CHECK_TRACE("speak: inserted " << words);
  if (checking_) {
    // What the field now holds, read back in the page's own world.
    if (speak_->native) {
      LOG(WARNING) << "check: speak: field reads " << address_->GetText().ToString();
    } else if (speak_->browser) {
      EvaluateInPage(speak_->browser,
                     "(() => { const e = document.activeElement; return e ? String(e.value ?? e.innerText) : ''; })()",
                     [](CefRefPtr<CefValue> value) {
                       LOG(WARNING) << "check: speak: field reads "
                                    << (value && value->GetType() == VTYPE_STRING ? value->GetString().ToString() : "?");
                     });
    }
  }
  SpeakShow("complete");
  // The capsule stays a moment, longer while Use original can put the words as heard back.
  const int serial = speak_->serial;
  CefRefPtr<BrowserWindow> self(this);
  OnUiLater(speak_->can_restore ? 8000 : 1500, [self, serial]() {
    if (!self->speak_ || self->speak_->serial != serial || self->speak_->readout != "complete") return;
    self->SpeakEnd();
  });
}

void BrowserWindow::SpeakRestore() {
  if (!speak_ || !speak_->can_restore || speak_->original.empty() || !SpeakHasFocus()) return;
  speak_->can_restore = false;
  const std::string original = speak_->original;
  speak_->original.clear();
  if (speak_->native) {
    Speak& s = *speak_;
    const CefRange range = address_->GetSelectedRange();
    if (address_->GetText().ToString16() != s.native_after || range.from != s.inserted_to || range.to != s.inserted_to) {
      SpeakEnd();
      return;
    }
    address_->SelectRange(CefRange(static_cast<uint32_t>(s.inserted_from), static_cast<uint32_t>(s.inserted_to)));
    address_->InsertOrReplaceText((s.inserted_space ? " " : "") + original);
    s.words = original;
    CHECK_TRACE("speak: restored " << original);
    SpeakShow("complete");
    return;
  }
  const int serial = speak_->serial;
  CefRefPtr<BrowserWindow> self(this);
  SpeakScript("restore", original, [self, serial, original](CefRefPtr<CefValue> restored) {
    if (!self->speak_ || self->speak_->serial != serial) return;
    if (!restored || restored->GetType() != VTYPE_BOOL || !restored->GetBool()) return self->SpeakEnd();
    self->speak_->words = original;
    CHECK_TRACE_OF(self, "speak: restored " << original);
    self->SpeakShow("complete");
  });
}

// ---- The field ----------------------------------------------------------------------

bool BrowserWindow::SpeakHasFocus() {
  if (!speak_ || !window_ || (!window_->IsActive() && !checking_)) return false;
  if (speak_->native) return address_ && address_->HasFocus();
  const Tab* tab = FindTab(speak_->browser);
  return tab && tab->id == speak_->tab && tab->url == speak_->url && tab->view && tab->view->IsDrawn();
}

void BrowserWindow::SpeakVerify(std::function<void(bool)> done) {
  if (!SpeakHasFocus()) return done(false);
  if (speak_->native) return done(true);
  SpeakScript("verify", std::string(), [done](CefRefPtr<CefValue> answer) {
    done(answer && answer->GetType() == VTYPE_BOOL && answer->GetBool());
  });
}

void BrowserWindow::SpeakScript(const std::string& kind, const std::string& text,
                                std::function<void(CefRefPtr<CefValue>)> done) {
  if (!speak_ || speak_->native || !speak_->browser || !speak_->world) return done(nullptr);
  CefRefPtr<CefDictionaryValue> params = CefDictionaryValue::Create();
  params->SetString("expression", core::SpeakScript(kind, speak_->token, text));
  params->SetInt("contextId", speak_->world);
  params->SetBool("returnByValue", true);
  SendDevTools(speak_->browser, "Runtime.evaluate", params, [done](CefRefPtr<CefDictionaryValue> answer) {
    // {"result":{"type":"object","value":{…}}}; a thrown error has no "value".
    CefRefPtr<CefValue> value;
    if (answer && !answer->HasKey("exceptionDetails")) {
      CefRefPtr<CefDictionaryValue> inner = answer->GetDictionary("result");
      if (inner && inner->HasKey("value")) value = inner->GetValue("value")->Copy();
    }
    done(value);
  });
}

void BrowserWindow::SpeakRefocus() {
  if (!speak_) return;
  if (speak_->native) {
    if (address_ && !address_->HasFocus()) {
      BringOutToolbar();
      address_->RequestFocus();
    }
    return;
  }
  if (Tab* tab = FindTab(speak_->browser); tab && tab->view) tab->view->RequestFocus();
}

void BrowserWindow::SpeakWatchFocus(int serial) {
  if (!speak_ || speak_->serial != serial) return;
  CefRefPtr<BrowserWindow> self(this);
  auto again = [self, serial]() { OnUiLater(300, [self, serial]() { self->SpeakWatchFocus(serial); }); };
  // A press on the capsule gives the keys back to the field.
  if (speak_->view && speak_->view->HasFocus()) {
    SpeakRefocus();
    again();
    return;
  }
  if (speak_->checking_focus) {
    again();
    return;
  }
  speak_->checking_focus = true;
  SpeakVerify([self, serial, again](bool valid) {
    if (!self->speak_ || self->speak_->serial != serial) return;
    self->speak_->checking_focus = false;
    if (!valid) {
      CHECK_TRACE_OF(self, "speak: the field lost the caret");
      return self->SpeakDismiss();
    }
    again();
  });
}

// ---- The capsule ----------------------------------------------------------------------

void BrowserWindow::SpeakShow(const std::string& readout) {
  if (!speak_ || !window_) return;
  speak_->readout = readout;
  if (!speak_->view) {
    // Under the field, in the window: the page's place for a page's field, under the address bar for it.
    CefRect place;
    if (speak_->native) {
      const CefRect field = address_->GetBounds();
      CefPoint origin(0, field.height + 8);
      address_->ConvertPointToWindow(origin);
      const CefSize window = window_->GetSize();
      place = CefRect(std::max(8, std::min(origin.x, window.width - 8 - 440)), origin.y, 440, 135);
    } else {
      Tab* tab = FindTab(speak_->browser);
      if (!tab || !tab->view) return;
      CefPoint origin(static_cast<int>(speak_->place.x), static_cast<int>(speak_->place.y));
      tab->view->ConvertPointToWindow(origin);
      place = CefRect(origin.x, origin.y, static_cast<int>(speak_->place.width), static_cast<int>(speak_->place.height));
    }
    std::string mark = "argospeak";
    static std::mt19937 random{std::random_device{}()};
    for (int i = 0; i < 12; ++i) mark += "abcdefghijklmnopqrstuvwxyz0123456789"[random() % 36];
    const int serial = speak_->serial;
    CefRefPtr<BrowserWindow> self(this);
    speak_->page = new SpeakReadoutPage(
        mark, [self, serial](const std::string& line) { self->SpeakReadoutSaid(serial, line); },
        [self, serial]() {
          if (!self->speak_ || self->speak_->serial != serial) return;
          self->speak_->page_loaded = true;
          self->SpeakShow(self->speak_->readout);
        });
    CefBrowserSettings settings;
    settings.background_color = CefColorSetARGB(255, 0x1E, 0x1E, 0x1E);
    speak_->view = CefBrowserView::CreateBrowserView(
        speak_->page, "data:text/html;charset=utf-8," + CefURIEncode(core::SpeakPage(mark), false).ToString(), settings,
        nullptr, nullptr, speak_->page);
    // Not activatable and never focused: the keys stay with the field.
    speak_->view->SetFocusable(false);
    speak_->overlay = window_->AddOverlayView(speak_->view, CEF_DOCKING_MODE_CUSTOM, false);
    speak_->overlay->SetBounds(place);
    speak_->overlay->SetVisible(true);
    SpeakRefocus();
  }
  CHECK_TRACE("speak: capsule " << readout);
  if (!speak_->page_loaded || !speak_->view) return;
  if (CefRefPtr<CefBrowser> capsule = speak_->view->GetBrowser()) {
    const bool can_cancel = readout == "idle" || (!speak_->delivered && readout != "complete");
    capsule->GetMainFrame()->ExecuteJavaScript(
        core::SpeakShow(readout, readout == "complete" ? speak_->words : std::string(), can_cancel,
                        speak_->can_restore),
        "", 0);
  }
}

void BrowserWindow::SpeakReadoutSaid(int serial, const std::string& line) {
  if (!speak_ || speak_->serial != serial) return;
  // A press on the capsule may have taken the keys: back to the field first, then the button's work.
  SpeakRefocus();
  CefRefPtr<BrowserWindow> self(this);
  OnUiLater(60, [self, serial, line]() {
    if (!self->speak_ || self->speak_->serial != serial) return;
    if (line == "cancel") {
      const std::string readout = self->speak_->readout;
      if (readout == "idle" || (!self->speak_->delivered && readout != "complete")) self->SpeakDismiss();
    } else if (line == "restore") {
      self->SpeakRestore();
    } else if (line == "primary") {
      if (self->speak_->readout == "listening") {
        // Stop and insert text, as letting go does.
        ++self->speak_key_serial_;
        self->speak_keys_ = "idle";
        self->SpeakFinish();
      } else if (self->speak_->readout == "complete" && core::SpeakKey(self->speak_keys_, "toggleKey").action == "start") {
        // Dictate again, hands-free, into the same field.
        self->speak_keys_ = core::SpeakKey(self->speak_keys_, "toggleKey").state;
        self->SpeakStart(true);
      }
    }
  });
}

// ---- Settings ▸ Speak ------------------------------------------------------------------

// static
std::vector<core::SettingRow> BrowserWindow::SpeakSettingsRows() {
  const SpeakModel model = SpeakModelNow();
  return core::SpeakSettingsRows(model.state, model.progress, Model().error);
}

// static
void BrowserWindow::SpeakSetting(const std::string& key) {
  CEF_REQUIRE_UI_THREAD();
  ModelState& model = Model();
  std::error_code error;
  if (key == "speakRemove") {
    if (model.downloading) return;
    std::filesystem::remove(SpeakModelFile(), error);
    std::filesystem::remove(SpeakModelFile().parent_path() / "Whisper-Licenses.txt", error);
    model.failed = false;
    LOG(WARNING) << "speak: model removed";
  } else if (key == "speakCancel") {
    if (model.download) model.download->Kill();
    model.download.reset();
    model.downloading = false;
    std::filesystem::path part = SpeakModelFile();
    part += ".part";
    std::filesystem::remove(part, error);
    LOG(WARNING) << "speak: model download cancelled";
  } else if (key == "speakDownload") {
    if (model.downloading) return;
    model.downloading = true;
    model.failed = false;
    model.progress = 0;
    model.step = 0;
    model.error.clear();
    LOG(WARNING) << "speak: model downloading";
    model.download = SpeakProcess::Start(
        {L"--install", SpeakModelFile().wstring()},
        [](const std::string& line) {
          ModelState& m = Model();
          if (!m.downloading) return;
          if (line.rfind("progress ", 0) == 0) {
            m.progress = std::atof(line.c_str() + 9);
            // Settings shows each tenth, not each line.
            const int step = static_cast<int>(m.progress * 10);
            if (step != m.step) {
              m.step = step;
              RefreshSettingsPages();
            }
            return;
          }
          CefRefPtr<CefValue> value = CefParseJSON(line, JSON_PARSER_RFC);
          if (!value || value->GetType() != VTYPE_DICTIONARY) return;
          CefRefPtr<CefDictionaryValue> answer = value->GetDictionary();
          m.downloading = false;
          if (answer->GetBool("ok")) {
            LOG(WARNING) << "speak: model ready";
          } else {
            m.failed = true;
            m.error = answer->GetString("error").ToString();
            LOG(WARNING) << "speak: model download failed: " << m.error;
          }
          RefreshSettingsPages();
        },
        []() {
          ModelState& m = Model();
          m.download.reset();
          if (!m.downloading) return;
          m.downloading = false;
          m.failed = true;
          m.error = "it stopped";
          LOG(WARNING) << "speak: model download stopped";
          RefreshSettingsPages();
        });
    if (!model.download) {
      model.downloading = false;
      model.failed = true;
      model.error = "argo-speak.exe is missing";
    }
  }
  RefreshSettingsPages();
}

}  // namespace argo
