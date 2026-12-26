// What text typed in the address bar means: an address to open or a search.
// The rules follow ArgoCore's TypedURL and SearchEngine on the Mac, so the two
// builds agree on what "3.14" or "localhost:3000" opens.
#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace argo::core {

enum class SearchEngine { kGoogle, kDuckDuckGo, kBing, kKagi };

// Leading and trailing spaces and tabs removed.
std::string Trim(std::string_view s);

// True when the typed text is an address rather than a search.
bool LooksLikeUrl(std::string_view typed);

// The address typed text opens, with a scheme added when it has none:
// http for localhost and IPv4 hosts, https otherwise.
std::string FromInput(std::string_view typed);

// The engine's results page for a query.
std::string SearchUrl(SearchEngine engine, std::string_view query);

// What pressing Enter in the address bar opens. Empty when there is nothing to open.
std::string NavigationFor(std::string_view typed, SearchEngine engine);

// The page to open from Argo's command-line arguments (without the program's own
// name): the first that isn't a switch, a Windows file path as its file:// address.
// Empty when there is none.
std::string FirstPageArgument(const std::vector<std::string>& args);
// The file:// address of a Windows path (C:\\a b\\x.html, \\\\server\\share\\x.html), empty for
// anything else.
std::string FileUrlForPath(std::string_view path);

// The host of an http(s) address, or empty.
std::string HostOf(std::string_view url);

// The origin of an http(s) address, "scheme://host[:port]", or empty: what Clear
// Cookies and Refresh clears, as the Mac builds it (SiteData.swift).
std::string OriginOf(std::string_view url);

// What the address field says while nobody types in it: the site first, short enough for the sidebar. An https page's
// host without "www." and its path; the words after the host on a search engine's results ("google.com · argo ship").
// Any other address, http included, keeps its scheme.
std::string ShortAddress(std::string_view url);

// Text over as many lines as it needs, `most` at the most, broken between words. `fits` says whether a line does. What
// the last line has no room for stays on it, for the label to cut.
std::vector<std::string> WrapWords(std::string_view text, const std::function<bool(const std::string&)>& fits,
                                   size_t most);

// Copy URL as Markdown's link without ArgoCore: the tab's name, else its title,
// else the address's host, else the address, as the Mac's SidebarItem.displayTitle
// names a tab ("New Tab" for an empty one), then the address as it is.
std::string MarkdownLinkFor(std::string_view name, std::string_view title, std::string_view url);

// Copy URL as Quote's text without ArgoCore, as CleanURL.quote: the selection's words
// on one line in curly quotes, a line break, the address without its fragment and
// with a text fragment that scrolls to the words (the first and last five of more
// than ten). Every byte but ASCII letters, digits and ._~ is percent-encoded there.
// Empty when nothing is selected.
std::string QuoteLinkFor(std::string_view selection, std::string_view url);

// Paste and Go's text: the clipboard's on one line, its runs of spaces, tabs and
// line breaks as one space, as ArgoCore's PasteAndGo.line reads it. Empty when
// there is none, or more than an address bar takes (2,048 characters).
std::string PasteLine(std::string_view clipboard);

}  // namespace argo::core
