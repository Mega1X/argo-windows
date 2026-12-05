// Where Argo keeps its data on this computer: one folder holds the Chromium
// profile (cookies, history, cache) and the log.
#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace argo::core {

struct ProfilePaths {
  std::filesystem::path data_dir;    // everything Argo writes
  std::filesystem::path profile_dir; // Chromium's profile: cookies, history, storage
  std::filesystem::path log_file;
};

// Paths to and from UTF-8, the encoding every string in Argo uses.
std::filesystem::path PathFromUtf8(const std::string& utf8);
std::string PathToUtf8(const std::filesystem::path& path);

// ARGO_DATA_DIR wins, so test copies never touch the real profile. Otherwise
// %LOCALAPPDATA%\Argo on Windows, then $HOME/.argo for development on Linux.
// Nothing when no folder can be found.
std::optional<ProfilePaths> ResolveProfile(const std::optional<std::string>& argo_data_dir,
                                           const std::optional<std::string>& local_app_data,
                                           const std::optional<std::string>& home);

}  // namespace argo::core
