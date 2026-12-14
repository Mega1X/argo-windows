// The Library's files on this PC: the pictures and videos in the folders Media lists, and their small copies.
#pragma once

#include <string>
#include <vector>

#include "core/argocore.h"

namespace argo {

// The files at the top of each folder (by id: documents, desktop, screenshots, downloads, Windows' known folders),
// with when each last changed. `test_folder`, when not empty, stands for every folder (the website check's own).
std::vector<core::MediaFile> MediaFolderFiles(const std::vector<std::string>& folders, const std::string& test_folder);

// A picture's or video's small copy (at most `size` pixels a side) as Windows' own thumbnails make it, as a
// data:image/png address; empty where there is none.
std::string MediaThumbnail(const std::string& path, int size);

// The name of the app Windows opens the file with ("Photos"), empty where none is set.
std::string MediaAppName(const std::string& path);

// Copy Image / Copy Video in the Library's media preview: the file on the clipboard as File Explorer's Copy puts it,
// and a picture also as itself (PNG and a bitmap; `picture_copied` says whether it went). False where the file couldn't
// be put there, and on other systems.
bool CopyMediaToClipboard(const std::string& path, bool picture, bool* picture_copied = nullptr);

}  // namespace argo
