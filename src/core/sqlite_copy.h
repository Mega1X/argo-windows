#pragma once

#include <filesystem>
#include <string>

namespace argo::core {

// What a query finds in another browser's SQLite database, asked of a copy in the temporary folder so the browser may be
// running and its file is never written: every value as text, fields between U+001F and rows between U+001E. Empty when the
// file isn't there, isn't a database or can't be read. Windows' own SQLite (winsqlite3.dll) does the reading.
std::string QueryCopy(const std::filesystem::path& database, const char* sql);

}  // namespace argo::core
