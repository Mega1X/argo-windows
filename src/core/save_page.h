// Save Page As without ArgoCore: the file name the dialog suggests, and which
// format a name saves, as ArgoCore's SavePage decides them.
#pragma once

#include <string>
#include <string_view>

namespace argo::core {

// The page's title as an MHTML file's name ("Page.mhtml" for none), without the
// characters Windows' names can't hold, nor a trailing dot or space.
std::string SavePageNameFor(std::string_view title);
// Whether `path` saves the whole page as MHTML; a .html or .htm name saves its HTML.
bool SavePageSingleFileFor(std::string_view path);

}  // namespace argo::core
