#include "shell/files.h"

#include <cstdlib>
#include <iterator>
#include <string>
#include <system_error>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <knownfolders.h>
#include <objbase.h>
#include <shellapi.h>
#include <shlobj.h>
#else
#include <unistd.h>
#endif

namespace argo {

std::filesystem::path DownloadsFolder() {
  std::filesystem::path folder;
#if defined(_WIN32)
  PWSTR known = nullptr;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Downloads, KF_FLAG_CREATE, nullptr, &known)) && known) {
    folder = known;
  }
  CoTaskMemFree(known);
  if (folder.empty()) {
    if (const wchar_t* profile = _wgetenv(L"USERPROFILE")) folder = std::filesystem::path(profile) / L"Downloads";
  }
#else
  if (const char* home = std::getenv("HOME")) folder = std::filesystem::path(home) / "Downloads";
#endif
  if (folder.empty()) folder = std::filesystem::temp_directory_path();
  std::error_code error;
  std::filesystem::create_directories(folder, error);
  return folder;
}

bool OpenFile(const std::filesystem::path& file) {
#if defined(_WIN32)
  const auto result = reinterpret_cast<INT_PTR>(
      ShellExecuteW(nullptr, L"open", file.wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL));
  return result > 32;
#else
  if (fork() == 0) {
    execlp("xdg-open", "xdg-open", file.c_str(), static_cast<char*>(nullptr));
    _exit(127);
  }
  return true;
#endif
}

bool ShowInFolder(const std::filesystem::path& file) {
#if defined(_WIN32)
  // Explorer opens the folder with the file selected.
  const std::wstring arguments = L"/select,\"" + file.wstring() + L"\"";
  const auto result = reinterpret_cast<INT_PTR>(
      ShellExecuteW(nullptr, L"open", L"explorer.exe", arguments.c_str(), nullptr, SW_SHOWNORMAL));
  return result > 32;
#else
  return OpenFile(file.parent_path());
#endif
}

std::filesystem::path ProgramFile() {
#if defined(_WIN32)
  wchar_t exe[MAX_PATH * 4] = {};
  const DWORD length = GetModuleFileNameW(nullptr, exe, static_cast<DWORD>(std::size(exe)));
  if (length == 0 || length >= std::size(exe)) return {};
  return std::filesystem::path(std::wstring(exe, length));
#else
  std::error_code error;
  return std::filesystem::read_symlink("/proc/self/exe", error);
#endif
}

}  // namespace argo
