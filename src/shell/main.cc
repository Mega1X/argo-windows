// Argo for Windows: the entry point for the browser and for every Chromium
// helper process (renderer, GPU, network), which run this same executable.
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>

#if defined(_WIN32)
#include <windows.h>

#include "include/cef_sandbox_win.h"
#include "include/cef_version_info.h"
#endif

#include "core/profile.h"
#include "include/cef_app.h"
#include "shell/app.h"

namespace {

// An environment variable as UTF-8, or nothing when it is unset.
std::optional<std::string> Env(const char* name) {
#if defined(_WIN32)
  const std::wstring wide_name(name, name + std::strlen(name));
  const wchar_t* value = _wgetenv(wide_name.c_str());
  if (!value) return std::nullopt;
  const int bytes = WideCharToMultiByte(CP_UTF8, 0, value, -1, nullptr, 0, nullptr, nullptr);
  std::string utf8(bytes > 0 ? bytes - 1 : 0, '\0');
  if (bytes > 1) WideCharToMultiByte(CP_UTF8, 0, value, -1, utf8.data(), bytes, nullptr, nullptr);
  return utf8;
#else
  const char* value = std::getenv(name);
  return value ? std::optional<std::string>(value) : std::nullopt;
#endif
}

int Run(const CefMainArgs& main_args, void* sandbox_info) {
  CefRefPtr<argo::ArgoApp> app = new argo::ArgoApp;

  // A helper process does its work here and returns.
  const int helper_exit = CefExecuteProcess(main_args, app, sandbox_info);
  if (helper_exit >= 0) return helper_exit;

  const std::optional<argo::core::ProfilePaths> paths =
      argo::core::ResolveProfile(Env("ARGO_DATA_DIR"), Env("LOCALAPPDATA"), Env("HOME"));
  if (!paths) return 1;
  std::error_code error;
  std::filesystem::create_directories(paths->profile_dir, error);
  const std::filesystem::path profile = std::filesystem::absolute(paths->profile_dir, error);

  CefSettings settings;
  // On Windows, CEF's bootstrap.exe (renamed argo.exe) starts the sandbox and
  // loads this code from argo.dll. A build with -DUSE_SANDBOX=OFF, and the Linux
  // development build, run without it.
  settings.no_sandbox = sandbox_info == nullptr;
  CefString(&settings.root_cache_path) = argo::core::PathToUtf8(profile);
  CefString(&settings.cache_path) = argo::core::PathToUtf8(profile);
  CefString(&settings.log_file) = argo::core::PathToUtf8(paths->log_file);
  settings.log_severity = LOGSEVERITY_WARNING;
  settings.persist_session_cookies = true;
#if defined(NDEBUG)
  // A release build takes no engine switches from its command line (no
  // debugging port, no other data folder), only a page to open.
  settings.command_line_args_disabled = true;
#endif

  if (!CefInitialize(main_args, settings, app, sandbox_info)) return CefGetExitCode();
  CefRunMessageLoop();
  CefShutdown();
  return 0;
}

}  // namespace

#if defined(_WIN32) && defined(CEF_USE_BOOTSTRAP)
// Called by bootstrap.exe with the sandbox it has started.
CEF_BOOTSTRAP_EXPORT int RunWinMain(HINSTANCE instance, LPWSTR, int, void* sandbox_info,
                                    cef_version_info_t*) {
  return Run(CefMainArgs(instance), sandbox_info);
}
#elif defined(_WIN32)
int APIENTRY wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR, int) {
  return Run(CefMainArgs(instance), nullptr);
}
#else
int main(int argc, char* argv[]) {
  return Run(CefMainArgs(argc, argv), nullptr);
}
#endif
