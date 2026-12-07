// Decisions about downloads that need no window or engine, as the Mac makes them
// (ArgoCore's DownloadFileName and DownloadRow).
#pragma once

#include <filesystem>
#include <functional>
#include <string>

namespace argo::core {

// Where a download stands, as DownloadRow's states (in ArgoCoreC's numbering).
enum class DownloadState { kRunning = 0, kPaused = 1, kFailed = 2, kCancelled = 3 };

// The file name a download is saved as: only a name (no folders, no "." or
// ".." and not hidden), without the characters Windows refuses in a name, and
// "download" when nothing is left (DownloadFileName.sanitized).
std::string DownloadFileName(const std::string& suggested);

// The file in `folder` it is saved as: the name, with " (1)", " (2)", ... before
// its extension while that name is taken (DownloadFileName.unique).
std::filesystem::path DownloadPath(const std::filesystem::path& folder, const std::string& suggested,
                                   const std::function<bool(const std::filesystem::path&)>& exists);

// Sizes as the Mac shows them, 1000-based: "980 bytes", "12 KB", "3 MB", "1.5 GB".
std::string DownloadBytes(long long bytes);

}  // namespace argo::core
