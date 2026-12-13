#include "shell/default_browser.h"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif

namespace argo {

#if defined(_WIN32)
namespace {

// The installer's names: the app as RegisteredApplications lists it, and its kind of link (src: installer/argo.iss).
constexpr wchar_t kRegisteredName[] = L"Argo";
constexpr wchar_t kProgId[] = L"ArgoHTML";

bool HasValue(HKEY root, const wchar_t* key, const wchar_t* name) {
  return RegGetValueW(root, key, name, RRF_RT_REG_SZ, nullptr, nullptr, nullptr) == ERROR_SUCCESS;
}

std::wstring StringValue(HKEY root, const wchar_t* key, const wchar_t* name) {
  wchar_t value[256] = {};
  DWORD size = sizeof(value);
  if (RegGetValueW(root, key, name, RRF_RT_REG_SZ, nullptr, value, &size) != ERROR_SUCCESS) return {};
  return value;
}

}  // namespace

bool ArgoRegistered() {
  constexpr wchar_t kApps[] = L"Software\\RegisteredApplications";
  return HasValue(HKEY_CURRENT_USER, kApps, kRegisteredName) || HasValue(HKEY_LOCAL_MACHINE, kApps, kRegisteredName);
}

bool ArgoIsDefault() {
  // Windows 11 24H2 keeps the choice under UserChoiceLatest, earlier ones under UserChoice.
  constexpr wchar_t kHttps[] = L"Software\\Microsoft\\Windows\\Shell\\Associations\\UrlAssociations\\https\\";
  for (const wchar_t* choice : {L"UserChoiceLatest", L"UserChoice"}) {
    const std::wstring key = std::wstring(kHttps) + choice;
    const std::wstring prog_id = StringValue(HKEY_CURRENT_USER, key.c_str(), L"ProgId");
    if (!prog_id.empty()) return prog_id == kProgId;
  }
  return false;
}

bool OpenWindowsSettings(const std::string& address) {
  if (address.rfind("ms-settings:", 0) != 0) return false;
  const std::wstring wide(address.begin(), address.end());  // ASCII by construction
  const auto result = reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", wide.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
  return result > 32;
}

#else

bool ArgoRegistered() { return false; }
bool ArgoIsDefault() { return false; }
bool OpenWindowsSettings(const std::string&) { return false; }

#endif

}  // namespace argo
