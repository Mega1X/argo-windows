#include "shell/model_bridge.h"

#include <string>
#include <thread>
#include <utility>

#include "include/base/cef_callback.h"
#include "include/cef_parser.h"
#include "include/cef_task.h"
#include "include/wrapper/cef_closure_task.h"
#include "include/wrapper/cef_helpers.h"

#if defined(_WIN32)
#include <windows.h>
#endif

namespace argo {

namespace {

core::ModelState& Shared() {
  static core::ModelState state;
  return state;
}

#if defined(_WIN32)
std::wstring Folder() {
  wchar_t path[MAX_PATH];
  const DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
  std::wstring folder(path, length);
  const size_t slash = folder.find_last_of(L"\\/");
  return slash == std::wstring::npos ? std::wstring() : folder.substr(0, slash);
}

// `program`, beside argo.exe, with `arguments` and `input` on its standard input: its last line of output, empty when it
// could not run.
std::string Run(const std::wstring& program, const std::wstring& arguments, const std::string& input = std::string()) {
  const std::wstring exe = Folder() + L"\\" + program;
  std::wstring command = L"\"" + exe + L"\" " + arguments;
  // Windows may still be finishing a registration for a moment ("currently updating"): a few tries.
  for (int attempt = 0; attempt < 5; ++attempt) {
    SECURITY_ATTRIBUTES inherit{sizeof inherit, nullptr, TRUE};
    HANDLE read = nullptr;
    HANDLE write = nullptr;
    if (!CreatePipe(&read, &write, &inherit, 0)) return std::string();
    SetHandleInformation(read, HANDLE_FLAG_INHERIT, 0);
    HANDLE input_read = nullptr;
    HANDLE input_write = nullptr;
    if (!input.empty()) {
      if (!CreatePipe(&input_read, &input_write, &inherit, static_cast<DWORD>(input.size() + 1))) {
        CloseHandle(read);
        CloseHandle(write);
        return std::string();
      }
      SetHandleInformation(input_write, HANDLE_FLAG_INHERIT, 0);
    }
    STARTUPINFOW startup{};
    startup.cb = sizeof startup;
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdOutput = write;
    startup.hStdError = write;
    startup.hStdInput = input_read;
    PROCESS_INFORMATION process{};
    std::wstring line = command;
    const BOOL started = CreateProcessW(exe.c_str(), line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
                                        Folder().c_str(), &startup, &process);
    CloseHandle(write);
    if (input_read) CloseHandle(input_read);
    if (!started) {
      CloseHandle(read);
      if (input_write) CloseHandle(input_write);
      Sleep(2000);
      continue;
    }
    if (input_write) {
      // The child reads all of its input before it writes, so this can't wait on a full output pipe.
      DWORD wrote = 0;
      WriteFile(input_write, input.data(), static_cast<DWORD>(input.size()), &wrote, nullptr);
      CloseHandle(input_write);
    }
    std::string output;
    char buffer[4096];
    DWORD got = 0;
    while (ReadFile(read, buffer, sizeof buffer, &got, nullptr) && got) output.append(buffer, got);
    CloseHandle(read);
    WaitForSingleObject(process.hProcess, 60000);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    // The last line that isn't empty.
    while (!output.empty() && (output.back() == '\n' || output.back() == '\r')) output.pop_back();
    const size_t newline = output.find_last_of('\n');
    return newline == std::string::npos ? output : output.substr(newline + 1);
  }
  return std::string();
}
#else
std::string Run(const std::wstring&, const std::wstring&, const std::string& = std::string()) { return std::string(); }
#endif

std::string RunModel(const std::wstring& arguments, const std::string& input = std::string()) {
  return Run(L"argo-model.exe", arguments, input);
}

CefRefPtr<CefDictionaryValue> Parsed(const std::string& line) {
  CefRefPtr<CefValue> value = CefParseJSON(line, JSON_PARSER_RFC);
  if (!value || value->GetType() != VTYPE_DICTIONARY) return nullptr;
  return value->GetDictionary()->Copy(false);
}

// Reads `line` (argo-model.exe --status) into the shared state; on the UI thread.
void TakeStatus(const std::string& line) {
  core::ModelState& state = Shared();
  state.checked = true;
  CefRefPtr<CefDictionaryValue> status = Parsed(line);
  if (!status) {
    state.identity = false;
    state.state = "unavailable";
    LOG(WARNING) << "model: argo-model.exe didn't answer";
    return;
  }
  state.identity = status->GetBool("identity");
  state.state = status->GetString("state").ToString();
  LOG(WARNING) << "model: identity " << (state.identity ? "yes" : "no") << ", state " << state.state
               << (status->GetString("error").empty() ? "" : ", " + status->GetString("error").ToString());
}

void OnUi(std::function<void()> task) {
  CefPostTask(TID_UI, base::BindOnce([](std::function<void()> f) { f(); }, std::move(task)));
}

// A PC that can run the model may not have fetched it yet, and Windows fetches it only when asked: asks, in the
// background, and calls `done` again with what Windows says then.
void PrepareIfNeeded(std::function<void()> done) {
  static bool preparing = false;
  if (preparing || !Shared().identity || Shared().state != "notReady") return;
  preparing = true;
  std::function<void()> work = [done]() {
    const std::string line = RunModel(L"--prepare");
    OnUi([line, done]() {
      preparing = false;
      // Ended by a setup meanwhile: that one says the state.
      if (line.empty() || Shared().setting_up) return;
      TakeStatus(line);
      if (done) done();
    });
  };
  std::thread(std::move(work)).detach();
}

}  // namespace

// static
const core::ModelState& ModelBridge::State() { return Shared(); }

// static
void ModelBridge::Refresh(std::function<void()> done) {
  std::function<void()> work = [done]() {
    const std::string line = RunModel(L"--status");
    OnUi([line, done]() {
      TakeStatus(line);
      if (done) done();
      PrepareIfNeeded(done);
    });
  };
  // A thread of its own: setup can wait minutes on Windows' permission prompt.
  std::thread(std::move(work)).detach();
}

// static
void ModelBridge::Ask(const std::string& request, std::function<void(const std::string&)> done) {
  std::function<void()> work = [request, done]() {
    const std::string line = RunModel(L"--ask", request);
    OnUi([line, done]() { done(line); });
  };
  // A thread of its own: an answer takes seconds.
  std::thread(std::move(work)).detach();
}

// static
void ModelBridge::SetUp(std::function<void()> done) {
  CEF_REQUIRE_UI_THREAD();
  core::ModelState& state = Shared();
  if (state.setting_up) return;
  state.setting_up = true;
  state.setup_error.clear();
  std::function<void()> work = [done]() {
#if defined(_WIN32)
    const std::string setup = Run(L"argo-identity.exe", L"--setup \"" + Folder() + L"\"");
#else
    const std::string setup;
#endif
    const std::string status = RunModel(L"--status");
    OnUi([setup, status, done]() {
      core::ModelState& state = Shared();
      state.setting_up = false;
      CefRefPtr<CefDictionaryValue> result = Parsed(setup);
      if (!result) {
        state.setup_error = "argo-identity.exe didn't run";
      } else if (!result->GetBool("ok")) {
        const std::string step = result->GetString("step").ToString();
        const std::string error = result->GetString("error").ToString();
        state.setup_error = step == "trust" && error == "trust: declined" ? error : step + ": " + error;
      }
      LOG(WARNING) << "model: setup " << (state.setup_error.empty() ? "done" : state.setup_error);
      TakeStatus(status);
      if (done) done();
      PrepareIfNeeded(done);
    });
  };
  // A thread of its own: setup can wait minutes on Windows' permission prompt.
  std::thread(std::move(work)).detach();
}

}  // namespace argo
