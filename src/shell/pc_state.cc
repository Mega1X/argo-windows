#include "shell/pc_state.h"

#include <chrono>
#include <cstdlib>
#include <optional>

#ifdef _WIN32
#include <windows.h>
#include <netlistmgr.h>
#endif

namespace argo {

namespace {

#ifdef _WIN32
bool Metered() {
  const HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  bool metered = false;
  INetworkCostManager* costs = nullptr;
  if (SUCCEEDED(CoCreateInstance(CLSID_NetworkListManager, nullptr, CLSCTX_ALL, IID_INetworkCostManager,
                                 reinterpret_cast<void**>(&costs))) && costs) {
    DWORD cost = 0;
    if (SUCCEEDED(costs->GetCost(&cost, nullptr))) {
      metered = (cost & (NLM_CONNECTION_COST_FIXED | NLM_CONNECTION_COST_VARIABLE | NLM_CONNECTION_COST_OVERDATALIMIT |
                         NLM_CONNECTION_COST_ROAMING)) != 0;
    }
    costs->Release();
  }
  if (SUCCEEDED(init)) CoUninitialize();
  return metered;
}
#endif

PCState Read() {
  PCState state;
#ifdef _WIN32
  SYSTEM_POWER_STATUS power{};
  if (GetSystemPowerStatus(&power)) state.battery_saver = power.SystemStatusFlag == 1;
  MEMORYSTATUSEX memory{};
  memory.dwLength = sizeof(memory);
  if (GlobalMemoryStatusEx(&memory)) state.memory_load = static_cast<int>(memory.dwMemoryLoad);
  state.metered = Metered();
#endif
  return state;
}

}  // namespace

PCState CurrentPCState() {
  static std::optional<PCState> kept;
  static std::chrono::steady_clock::time_point read_at;
  const auto now = std::chrono::steady_clock::now();
  if (!kept || now - read_at > std::chrono::seconds(30)) {
    kept = Read();
    read_at = now;
  }
  return *kept;
}

WindowsVersion CurrentWindowsVersion() {
  WindowsVersion version;
#ifdef _WIN32
  using RtlGetVersionFn = LONG(WINAPI*)(OSVERSIONINFOW*);
  if (HMODULE ntdll = GetModuleHandleW(L"ntdll.dll")) {
    if (auto get = reinterpret_cast<RtlGetVersionFn>(GetProcAddress(ntdll, "RtlGetVersion"))) {
      OSVERSIONINFOW info = {};
      info.dwOSVersionInfoSize = sizeof(info);
      if (get(&info) == 0) version = {info.dwMajorVersion, info.dwMinorVersion, info.dwBuildNumber};
    }
  }
#endif
  return version;
}

bool WindowsAppsDark() {
#ifdef _WIN32
  DWORD light = 1, size = sizeof(light);
  return RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                      L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &size) == ERROR_SUCCESS && light == 0;
#else
  return false;
#endif
}

}  // namespace argo
