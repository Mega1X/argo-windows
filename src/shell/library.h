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

}  // namespace argo
