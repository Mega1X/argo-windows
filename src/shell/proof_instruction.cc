#include "shell/proof_instruction.h"

#include <algorithm>
#include <cstdlib>
#include <random>
#include <utility>
#include <vector>

#include "core/argocore.h"
#include "core/profile.h"
#include "include/base/cef_callback.h"
#include "include/base/cef_logging.h"
#include "include/cef_parser.h"
#include "include/cef_task.h"
#include "include/wrapper/cef_closure_task.h"
#include "include/wrapper/cef_helpers.h"
#include "shell/app_icon.h"
#include "shell/proof_engine.h"

namespace argo {

namespace {

constexpr int kClose = 1;
constexpr int kKeyEscape = 0x1B;
constexpr int kWidth = 354;   // the Mac's popup, 338 points wide, and Windows' frame
constexpr int kHeight = 262;
constexpr int kListenMs = 15000;       // the Mac's limit for an instruction
constexpr int kTranscribeMs = 100000;  // Whisper's 90 seconds, and a little more to say so

// The one that's open.
CefRefPtr<ProofInstruction>& Shown() {
  static CefRefPtr<ProofInstruction> shown;
  return shown;
}

// A mark the page is made with, so only its own lines count.
std::string NewMark() {
  static std::mt19937_64 random{std::random_device{}()};
  return "argoinstruction" + std::to_string(random());
}

}  // namespace

// static
bool ProofInstruction::Open(CefRefPtr<CefWindow> parent, bool checking, std::function<void()> install,
                            std::function<void(const std::string&)> chose) {
  CEF_REQUIRE_UI_THREAD();
  CloseOpen();
  const std::string mark = NewMark();
  std::string html = core::ProofInstructionPage(ProofFolder(), mark);
  if (!parent || html.empty()) return false;
  CefRefPtr<ProofInstruction> made =
      new ProofInstruction(parent, mark, std::move(html), checking, std::move(install), std::move(chose));
  Shown() = made;
  CefWindow::CreateTopLevelWindow(made);
  return true;
}

// static
bool ProofInstruction::OpenOver(CefRefPtr<CefWindow> parent) {
  return Shown() && Shown()->parent_ && parent && Shown()->parent_->IsSame(parent);
}

// static
void ProofInstruction::CloseOpen() {
  CefRefPtr<ProofInstruction> shown = Shown();
  if (!shown) return;
  Shown() = nullptr;
  shown->chose_ = nullptr;
  shown->Finish(std::string());
}

void ProofInstruction::OnWindowCreated(CefRefPtr<CefWindow> window) {
  SetArgoIcon(window);
  window_ = window;
  window->SetTitle("Argo Proof");
  CefBrowserSettings settings;
  page_ = CefBrowserView::CreateBrowserView(this, "data:text/html;charset=utf-8," + CefURIEncode(html_, false).ToString(),
                                            settings, nullptr, nullptr, this);
  window->AddChildView(page_);
  window->SetAccelerator(kClose, kKeyEscape, false, false, false, false);
  // At the top right of the browser window, where the Mac's popup hangs.
  const CefRect beside = parent_->GetBoundsInScreen();
  window->SetBounds(CefRect(beside.x + (std::max)(0, beside.width - kWidth - 24), beside.y + 84, kWidth, kHeight));
  window->Show();
  window->Activate();
  page_->RequestFocus();
}

void ProofInstruction::OnWindowDestroyed(CefRefPtr<CefWindow> window) {
  CefRefPtr<ProofInstruction> keep(this);
  page_ = nullptr;
  window_ = nullptr;
  Finish(std::string());
  parent_ = nullptr;
}

bool ProofInstruction::OnAccelerator(CefRefPtr<CefWindow> window, int command_id) {
  if (command_id != kClose) return false;
  Finish(std::string());
  return true;
}

void ProofInstruction::OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int http_status_code) {
  if (!frame->IsMain() || !window_) return;
  if (checking_) LOG(WARNING) << "check: proof: instruction window open, model " << SpeakModelNow().state;
  // The page's own line stays until speech has something to say about its model.
  ShowModel();
}

bool ProofInstruction::OnConsoleMessage(CefRefPtr<CefBrowser> browser, cef_log_severity_t level,
                                        const CefString& message, const CefString& source, int line) {
  const std::string text = message.ToString();
  if (text.rfind(mark_ + " ", 0) == 0) {
    // Not from inside the page's own call: the window may close.
    CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<ProofInstruction> self, std::string said) { self->Said(said); },
                                       CefRefPtr<ProofInstruction>(this), text.substr(mark_.size() + 1)));
  }
  return true;
}

void ProofInstruction::Said(const std::string& line) {
  if (!window_) return;
  if (line == "speak") {
    Listen();
  } else if (line == "stop") {
    StopListening();
  } else if (line == "quiet") {
    Quiet();
    ShowModel();
  } else if (line == "install") {
    if (install_) install_();
    ShowModel();
  } else if (line == "cancel") {
    Finish(std::string());
  } else if (line.rfind("preview ", 0) == 0) {
    if (checking_) LOG(WARNING) << "check: proof: instruction gives " << line.substr(8);
    Finish(line.substr(8));
  }
}

void ProofInstruction::Finish(const std::string& style) {
  Quiet();
  std::function<void(const std::string&)> chose = std::move(chose_);
  chose_ = nullptr;
  if (Shown() && Shown().get() == this) Shown() = nullptr;
  if (window_) window_->Close();
  if (chose) chose(style);
}

void ProofInstruction::Show(const std::string& state, const std::string& detail) {
  if (!page_) return;
  if (CefRefPtr<CefBrowser> browser = page_->GetBrowser()) {
    browser->GetMainFrame()->ExecuteJavaScript(core::ProofInstructionSpeech(state, detail), "", 0);
  }
}

void ProofInstruction::ShowModel() {
  if (!window_ || process_) return;
  const SpeakModel model = SpeakModelNow();
  Show(model.state, std::to_string(model.progress));
  if (model.state != "downloading") return;
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<ProofInstruction> self) { self->ShowModel(); },
                                            CefRefPtr<ProofInstruction>(this)), 1000);
}

void ProofInstruction::Listen() {
  if (process_) return;
  if (SpeakModelNow().state != "ready") {
    ShowModel();
    return;
  }
  const int serial = ++serial_;
  std::vector<std::wstring> arguments = {L"--listen", SpeakModelFile().wstring()};
  // The website check speaks from a recording of its own, as CI has no microphone.
  if (checking_) {
    if (const char* wave = std::getenv("ARGO_TEST_SPEAK_WAV"); wave && *wave) {
      arguments.push_back(L"--wav");
      arguments.push_back(core::PathFromUtf8(wave).wstring());
    }
  }
  CefRefPtr<ProofInstruction> self(this);
  process_ = SpeakProcess::Start(
      arguments, [self, serial](const std::string& line) { self->Heard(serial, line); },
      [self, serial]() {
        // It stopped without an answer.
        if (self->serial_ != serial || !self->process_) return;
        self->Quiet();
        self->Show("error", core::SpeakMessage("inference"));
      });
  if (!process_) Show("error", core::SpeakMessage("helper"));
}

void ProofInstruction::Heard(int serial, const std::string& line) {
  if (serial_ != serial || !process_ || !window_) return;
  if (line == "ready") {
    if (checking_) LOG(WARNING) << "check: proof: instruction listening";
    Show("listening");
    CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<ProofInstruction> self, int serial) {
      if (self->serial_ == serial) self->StopListening();
    }, CefRefPtr<ProofInstruction>(this), serial), kListenMs);
    return;
  }
  if (line.empty() || line[0] != '{') return;
  Quiet();
  const core::SpeakOutcome outcome = core::SpeakOutcomeOf(line);
  if (checking_) LOG(WARNING) << "check: proof: instruction " << (outcome.ok ? "heard" : "not heard: " + outcome.text);
  Show(outcome.ok ? "heard" : "error", outcome.text);
}

void ProofInstruction::StopListening() {
  if (!process_ || stopping_) return;
  stopping_ = true;
  process_->Send("stop");
  Show("thinking");
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<ProofInstruction> self, int serial) {
    if (self->serial_ != serial || !self->process_) return;
    self->Quiet();
    self->Show("error", core::SpeakMessage("deadline"));
  }, CefRefPtr<ProofInstruction>(this), serial_), kTranscribeMs);
}

void ProofInstruction::Quiet() {
  ++serial_;
  stopping_ = false;
  if (std::shared_ptr<SpeakProcess> process = std::move(process_)) process->Kill();
  process_ = nullptr;
}

}  // namespace argo
