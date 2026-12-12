// The person's own folders and files, for downloads: where they go, and opening
// one or showing it in its folder.
#pragma once

#include <filesystem>

namespace argo {

// The person's Downloads folder (Windows' known folder, which they may have
// moved; ~/Downloads elsewhere), made if it isn't there yet.
std::filesystem::path DownloadsFolder();

// Opens the file with the app the system opens it with. False where it couldn't.
bool OpenFile(const std::filesystem::path& file);

// Shows the file selected in its folder (File Explorer). False where it couldn't.
bool ShowInFolder(const std::filesystem::path& file);

// Argo's own program (argo.exe), for Show App in File Explorer. Empty where it can't be told.
std::filesystem::path ProgramFile();

}  // namespace argo
