// What Windows says about the PC, for Lookout: battery saver, a metered connection
// and how much memory is in use. Read on the UI thread, kept 30 seconds.
#pragma once

#include <string>

namespace argo {

struct PCState {
  bool battery_saver = false;  // Windows' battery saver (energy saver)
  bool metered = false;        // the connection in use is metered, or over its data limit
  int memory_load = 0;         // percentage of physical memory in use
};

// The PC's state now. All false and 0 on systems other than Windows.
PCState CurrentPCState();

// The Windows version's numbers, as the system has them (RtlGetVersion: unlike
// GetVersionEx it doesn't answer for an older Windows). Zeros elsewhere.
struct WindowsVersion {
  unsigned major = 0, minor = 0, build = 0;
};
WindowsVersion CurrentWindowsVersion();

// Whether Windows shows apps dark (Settings > Personalization > Colors), read now. False elsewhere.
bool WindowsAppsDark();

// The PC's name, as other computers show it, and what tells it from them after a reinstall (Windows' machine id).
std::string PcName();
std::string PcSeed();

}  // namespace argo
