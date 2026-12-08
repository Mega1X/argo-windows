// The page a new tab opens on: a greeting over Argo's start glow. It is built
// into the app as a data: address, so a new tab asks nothing of the network.
#pragma once

#include <string>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace argo::core {

// A greeting for the hour (0-23). `seed` picks among the hour's greetings so it
// changes each time.
std::string Greeting(int hour, unsigned seed);

// The start page for a greeting, as an address a tab can load.
std::string StartPageUrl(std::string_view greeting);

// True for an address StartPageUrl made. The address bar shows it as empty.
bool IsStartPage(std::string_view url);

// A page View History lists: its address, title and last visit (seconds since 1970).
struct HistoryRow {
  std::string url;
  std::string title;
  long long visited = 0;
};

// View History's page for `rows` (the latest first), built into the app as a
// data: address like the start page: grouped by day in the PC's own time, with a
// field that narrows it while typing. A page opens where it's clicked.
std::string HistoryPageUrl(const std::vector<HistoryRow>& rows);

// True for an address HistoryPageUrl made.
bool IsHistoryPage(std::string_view url);

// View Archive…'s page for `rows`, the tabs archive.json keeps (`visited`: when
// each was archived, the latest first), built like the history page.
std::string ArchivePageUrl(const std::vector<HistoryRow>& rows);

// True for an address ArchivePageUrl made.
bool IsArchivePage(std::string_view url);

// A row of the settings page, as ArgoCore's SettingsPage gives it.
struct SettingRow {
  std::string section;  // "Search", "Content blocking", ...
  std::string key;      // settings.json's key, or the button's action
  std::string kind;     // toggle, choice or button
  std::string value;    // "1"/"0", the chosen option, or empty
  std::string label;
  std::string detail;
  std::vector<std::pair<std::string, std::string>> options;  // value and label; a button's title
};

// Settings… (Ctrl+,): Argo's own page of `rows`, built into the app like the
// history page. A change goes back to Argo as the page's own fragment,
// "#argo:<token>:<n>:<key>=<value>", which only this page knows `token` for.
// Without rows (no ArgoCore) it says settings can't be changed in this build.
std::string SettingsPageUrl(const std::vector<SettingRow>& rows, std::string_view token);

// True for an address SettingsPageUrl made, with or without a fragment.
bool IsSettingsPage(std::string_view url);

// The change a settings page's address carries for `token` ({key, value}), or
// nullopt for none, another page or another token.
std::optional<std::pair<std::string, std::string>> SettingsPageChange(std::string_view url, std::string_view token);

// The start page, the history page, the archive page or the settings page: Argo's own, not a page to save, archive,
// show in the address bar or copy.
bool IsBuiltInPage(std::string_view url);

}  // namespace argo::core
