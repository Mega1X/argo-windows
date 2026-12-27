// Argo for Windows: the entry point for the browser and for every Chromium
// helper process (renderer, GPU, network), which run this same executable.
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <windows.h>

#include <aclapi.h>
#include <sddl.h>
#include <shellapi.h>

#if defined(_MSC_VER)
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "shell32.lib")
#endif

#include "include/cef_sandbox_win.h"
#include "include/cef_version_info.h"
#endif

#include "core/address.h"
#include "core/argocore.h"
#include "core/profile.h"
#include "include/cef_app.h"
#include "shell/agents.h"
#include "shell/app.h"
#include "shell/helper_app.h"
#include "shell/updates.h"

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

#if defined(_WIN32)
// Chromium's network service runs in a "less privileged app container", which
// can read only folders that grant ALL RESTRICTED APPLICATION PACKAGES
// (S-1-15-2-2) read and execute. A folder Argo was unzipped into doesn't, and then
// no site loads. Grants it on Argo's own folder, as `icacls <dir> /grant
// *S-1-15-2-2:(OI)(CI)(RX)` would. True when the folder already had it or now has it.
bool GrantSandboxReadAccess() {
  wchar_t exe[MAX_PATH * 4];
  const DWORD length = GetModuleFileNameW(nullptr, exe, static_cast<DWORD>(std::size(exe)));
  if (length == 0 || length >= std::size(exe)) return false;
  std::wstring dir(exe, length);
  dir.erase(dir.find_last_of(L"\\/"));

  PSID sid = nullptr;
  if (!ConvertStringSidToSidW(L"S-1-15-2-2", &sid)) return false;
  constexpr DWORD kNeeded = FILE_GENERIC_READ | FILE_GENERIC_EXECUTE;

  bool granted = false;
  PACL acl = nullptr;
  PSECURITY_DESCRIPTOR descriptor = nullptr;
  if (GetNamedSecurityInfoW(dir.c_str(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, nullptr,
                            nullptr, &acl, nullptr, &descriptor) == ERROR_SUCCESS) {
    ACL_SIZE_INFORMATION info{};
    if (acl && GetAclInformation(acl, &info, sizeof(info), AclSizeInformation)) {
      for (DWORD i = 0; i < info.AceCount && !granted; ++i) {
        void* ace = nullptr;
        if (!GetAce(acl, i, &ace)) continue;
        auto* allowed = static_cast<ACCESS_ALLOWED_ACE*>(ace);
        granted = allowed->Header.AceType == ACCESS_ALLOWED_ACE_TYPE &&
                  EqualSid(&allowed->SidStart, sid) && (allowed->Mask & kNeeded) == kNeeded;
      }
    }
    if (!granted) {
      EXPLICIT_ACCESS_W access{};
      access.grfAccessPermissions = kNeeded;
      access.grfAccessMode = GRANT_ACCESS;
      access.grfInheritance = SUB_CONTAINERS_AND_OBJECTS_INHERIT;
      access.Trustee.TrusteeForm = TRUSTEE_IS_SID;
      access.Trustee.TrusteeType = TRUSTEE_IS_WELL_KNOWN_GROUP;
      access.Trustee.ptstrName = static_cast<LPWSTR>(sid);
      PACL updated = nullptr;
      if (SetEntriesInAclW(1, &access, acl, &updated) == ERROR_SUCCESS) {
        // Also passes the grant down to the files already in the folder.
        granted = SetNamedSecurityInfoW(dir.data(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION,
                                        nullptr, nullptr, updated, nullptr) == ERROR_SUCCESS;
        LocalFree(updated);
      }
    }
    LocalFree(descriptor);
  }
  LocalFree(sid);
  return granted;
}
#endif

// The folder argo.exe (or, on Linux, argo) is in.
std::filesystem::path ExeFolder() {
#if defined(_WIN32)
  wchar_t exe[MAX_PATH * 4];
  const DWORD length = GetModuleFileNameW(nullptr, exe, static_cast<DWORD>(std::size(exe)));
  if (length == 0 || length >= std::size(exe)) return {};
  return std::filesystem::path(std::wstring(exe, length)).parent_path();
#else
  std::error_code error;
  return std::filesystem::read_symlink("/proc/self/exe", error).parent_path();
#endif
}

// The program's arguments after its own name, as UTF-8.
std::vector<std::string> Arguments(int argc, char* argv[]) {
  std::vector<std::string> args;
#if defined(_WIN32)
  (void)argc;
  (void)argv;
  int count = 0;
  wchar_t** wide = CommandLineToArgvW(GetCommandLineW(), &count);
  for (int i = 1; wide && i < count; ++i) {
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, wide[i], -1, nullptr, 0, nullptr, nullptr);
    std::string utf8(bytes > 0 ? bytes - 1 : 0, '\0');
    if (bytes > 1) WideCharToMultiByte(CP_UTF8, 0, wide[i], -1, utf8.data(), bytes, nullptr, nullptr);
    args.push_back(utf8);
  }
  LocalFree(wide);
#else
  for (int i = 1; i < argc; ++i) args.emplace_back(argv[i]);
#endif
  return args;
}

int Run(const CefMainArgs& main_args, void* sandbox_info, std::vector<std::string> args) {
  const std::optional<argo::core::ProfilePaths> paths =
      argo::core::ResolveProfile(Env("ARGO_DATA_DIR"), Env("LOCALAPPDATA"), Env("HOME"));
  // The installer opens Argo just before it ends itself.
  const bool stays = std::any_of(args.begin(), args.end(), [](const std::string& arg) {
    return arg.rfind("--type=", 0) == 0 || arg == "--after-update";
  });
  if (!stays && paths && argo::LeaveToInstaller(paths->data_dir)) return 0;

  // A helper process (renderer, GPU, network) does its work here and returns.
  const int helper_exit = CefExecuteProcess(main_args, new argo::HelperApp(), sandbox_info);
  if (helper_exit >= 0) return helper_exit;

  bool network_sandbox_off = false;
#if defined(_WIN32)
  // If the folder can't be opened to the sandbox (a read-only or FAT drive), the
  // network service runs unsandboxed rather than no site loading at all.
  if (sandbox_info && !GrantSandboxReadAccess()) network_sandbox_off = true;
#endif
  // ARGO_CHECK_FILE is for the build's website check only.
  CefRefPtr<argo::ArgoApp> app =
      new argo::ArgoApp(network_sandbox_off, argo::core::FirstPageArgument(args),
                        Env("ARGO_CHECK_FILE").value_or(std::string()));

  if (!paths) return 1;
  std::error_code error;
  std::filesystem::create_directories(paths->profile_dir, error);

  // ArgoCore's library, from Argo's own folder. Only a development build takes
  // another file (ARGO_CORE_LIBRARY): an installed Argo loads no code it didn't ship.
#if defined(NDEBUG)
  const std::optional<std::string> core_override;
#else
  const std::optional<std::string> core_override = Env("ARGO_CORE_LIBRARY");
#endif
  argo::core::LoadArgoCore(ExeFolder(), core_override, paths->data_dir);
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
  argo::StopAgents();
  CefShutdown();
  // An update downloaded and checked while Argo ran installs now that it has quit.
  argo::InstallKeptUpdate();
  return 0;
}

}  // namespace

#if defined(_WIN32) && defined(CEF_USE_BOOTSTRAP)
// Called by bootstrap.exe with the sandbox it has started.
CEF_BOOTSTRAP_EXPORT int RunWinMain(HINSTANCE instance, LPWSTR, int, void* sandbox_info,
                                    cef_version_info_t*) {
  return Run(CefMainArgs(instance), sandbox_info, Arguments(0, nullptr));
}
#elif defined(_WIN32)
int APIENTRY wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR, int) {
  return Run(CefMainArgs(instance), nullptr, Arguments(0, nullptr));
}
#else
int main(int argc, char* argv[]) {
  return Run(CefMainArgs(argc, argv), nullptr, Arguments(argc, argv));
}
#endif
