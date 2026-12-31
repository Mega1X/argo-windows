// Tests for src/core/argocore: the shell's way to ArgoCore. Without a library they
// check the C++ stand-ins; with --require-library (and ARGO_CORE_LIBRARY naming
// ArgoCoreC) they check that ArgoCore loads and answers as the stand-ins do.
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "core/address.h"
#include "core/argocore.h"
#include "core/incognito.h"
#include "core/sqlite_copy.h"

using namespace argo::core;

namespace {

int g_failures = 0;
int g_checks = 0;

// What the agents' server asked of the shell, from its own threads.
std::mutex g_agents_lock;
std::vector<std::string> g_agents_said;

void AgentsSaid(const char* op, long long id, const char* json) {
  std::lock_guard<std::mutex> hold(g_agents_lock);
  g_agents_said.push_back(std::string(op) + " " + std::to_string(id) + " " + json);
}

// Within ten seconds, a line starting with `start` that holds `part`.
bool AgentsSay(const std::string& start, const std::string& part) {
  for (int i = 0; i < 100; ++i) {
    {
      std::lock_guard<std::mutex> hold(g_agents_lock);
      for (const std::string& line : g_agents_said) {
        if (line.rfind(start, 0) == 0 && line.find(part) != std::string::npos) return true;
      }
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  return false;
}

void Check(bool ok, const std::string& what) {
  ++g_checks;
  if (!ok) {
    ++g_failures;
    std::fprintf(stderr, "failed: %s\n", what.c_str());
  }
}

}  // namespace

int main(int argc, char* argv[]) {
  const bool require = argc > 1 && std::strcmp(argv[1], "--require-library") == 0;
  const char* library = std::getenv("ARGO_CORE_LIBRARY");
  const std::filesystem::path data = std::filesystem::temp_directory_path() / "argocore-tests-data";
  std::filesystem::remove_all(data);
  std::filesystem::create_directories(data);

  // A settings.json that picks DuckDuckGo, as the Mac app writes it.
  if (require) {
    std::FILE* f = std::fopen((data / "settings.json").string().c_str(), "wb");
    std::fputs("{\n  \"searchEngine\" : \"duckduckgo\"\n}", f);
    std::fclose(f);
  }

  LoadArgoCore(std::filesystem::path("."),
               library ? std::optional<std::string>(library) : std::nullopt, data);
  std::printf("%s\n", ArgoCoreStatus().c_str());
  Check(ArgoCoreLoaded() == require, "loaded only when a library is required");

  const SearchEngine engine = require ? SearchEngine::kDuckDuckGo : SearchEngine::kGoogle;
  Check(SettingsSearchEngine() == engine, "the search engine comes from settings.json");

  // ArgoCore and the C++ stand-ins agree on what Enter opens.
  const std::vector<std::string> typed = {
      "example.com",  "  example.com/path?q=1  ", "https://example.com", "localhost:3000",
      "10.0.0.1",     "192.168.1.1:8080/admin",   "about:blank",         "3.14",
      "chapter-2.16", "how tall is everest",      "hello",               "c++ & rust",
      "a+b=c",        "   ",                      "sub.domain.co.uk:443"};
  for (const std::string& t : typed) {
    const std::string got = NavigationForTyped(t);
    const std::string expected = NavigationFor(t, engine);
    Check(got == expected, "'" + t + "' opens " + got + ", expected " + expected);
  }

  // Closing tabs: the one shown before, else the one above, else below, else none.
  Check(CloseSuccessorIndex(2, 0, 4) == std::optional<size_t>(0), "back to the tab shown before");
  Check(CloseSuccessorIndex(2, std::nullopt, 4) == std::optional<size_t>(1), "the tab above");
  Check(CloseSuccessorIndex(0, std::nullopt, 4) == std::optional<size_t>(1), "the tab below");
  Check(CloseSuccessorIndex(2, 2, 4) == std::optional<size_t>(1), "not the closing tab itself");
  Check(!CloseSuccessorIndex(0, std::nullopt, 1), "the last tab hands over to nothing");

  // The Mac's shortcuts, the same with ArgoCore or the C++ rules.
  Check(NumberedTabIndex(2, 5) == std::optional<size_t>(1), "Ctrl+2 shows the second tab");
  Check(NumberedTabIndex(9, 5) == std::optional<size_t>(4), "Ctrl+9 shows the last tab");
  Check(!NumberedTabIndex(6, 5), "no sixth tab");
  Check(NumberedSpaceIndex(2, 2) == std::optional<size_t>(1) && !NumberedSpaceIndex(3, 2), "Go to Space 2 of 2");
  Check(SteppedSpaceIndex(1, 1, 2) == std::optional<size_t>(0), "Next Space wraps to the first");
  Check(SteppedSpaceIndex(-1, 0, 3) == std::optional<size_t>(2), "Previous Space wraps to the last");
  Check(!SteppedSpaceIndex(1, 0, 1), "one space has nowhere to go");
  Check(RecentTabIndex({{0}, {5}, {60}}, 0, 1) == std::optional<size_t>(1), "Ctrl+Tab shows the tab shown before");
  Check(RecentTabIndex({{0}, {5}, {60}}, 0, -1) == std::optional<size_t>(2), "Ctrl+Shift+Tab, the one shown longest ago");
  Check(RecentTabIndex({{0}, {20, 7}, {2, 7}, {10}}, 0, 1) == std::optional<size_t>(2), "a split's newest pane");
  Check(RecentTabIndex({{3, 0, true, false}, {0}, {9}}, 1, 1) == std::optional<size_t>(2), "not a pinned tab not loaded");
  Check(!RecentTabIndex({{0}, {-1}}, 0, 1), "no tab shown before");

  // Copying a link drops its trackers only when ArgoCore is there to say which.
  const std::string link = "https://example.com/a?utm_source=x&id=4#top";
  Check(CleanUrl(link) == (require ? "https://example.com/a?id=4#top" : link), "copied links");

  if (!require) Check(!LookoutPress("https://a.example/", "https://a.example/b", LookoutPC{}) &&
                          !LookoutAhead("example.org", "navigate", "https://example.org/", LookoutPC{}),
                      "nothing loads early without ArgoCore");
  if (!require) Check(!ShieldOn() && !ShieldFor("https://example.com/").shielded, "nothing shielded without ArgoCore");

  {
    const std::string lists = BlockListsPageUrl("{\"groups\":[]}", "tok");
    Check(IsBlockListsPage(lists) && !IsShortcutsPage(lists), "the block lists page knows itself");
    const auto change = BoostEditorChange(lists + "#argo:tok:1:add=6162", "tok");
    Check(change && change->first == "add" && TextFromHex(change->second) == "ab", "and gives its changes");
  }

  // The settings page: rows from settings.json, and a change written there and read again.
  {
    const std::vector<SettingRow> rows = SettingsRows();
    if (require) {
      Check(rows.size() >= 6 && rows[0].key == "searchEngine" && rows[0].value == "duckduckgo", "the settings page's rows");
      Check(!ChangeSetting("searchEngine", "altavista") && !ChangeSetting("nothing", "1"), "a setting it hasn't is refused");
      Check(ChangeSetting("searchEngine", "bing") && SettingsSearchEngine() == SearchEngine::kBing, "the engine changes");
      Check(ChangeSetting("httpsOnly", "0") && !HttpsOnly(), "HTTPS-only turns off");
      Check(ChangeSetting("httpsOnly", "1") && HttpsOnly(), "and on");
      // Where downloads go, the question before quitting, and a switch read on its own.
      Check(!DownloadPlaceOf("").ask && DownloadPlaceOf("").folder.empty(), "the Downloads folder unless chosen");
      Check(ChangeSetting("downloadFolder", "|C:\\Files") && DownloadPlaceOf("").folder == "C:\\Files", "a folder of one's own");
      Check(ChangeSetting("downloadAsk", "|1") && DownloadPlaceOf("").ask, "or asked for each file");
      Check(ChangeSetting("downloadFolder", "|") && ChangeSetting("downloadAsk", "|0"), "and back");
      Check(!QuitQuestion(false) && QuitQuestion(true) && QuitQuestion(true)->no == "Keep browsing", "quitting asks while files download");
      Check(!SettingOn("warnBeforeQuitting") && ChangeSetting("warnBeforeQuitting", "1") && SettingOn("warnBeforeQuitting") &&
                QuitQuestion(false)->yes == "Quit" && ChangeSetting("warnBeforeQuitting", "0"),
            "and always when Settings says so");
      // The block lists page: a list added, refused twice, and gone again.
      std::string note;
      Check(ChangeBlockLists("add", "https://lists.example/mine.txt", &note) && note.empty(), "a list is added by its address");
      Check(!ChangeBlockLists("add", "https://lists.example/mine.txt", &note) && !note.empty(), "once");
      Check(BlockListsState("", false).find("lists.example") != std::string::npos, "the page shows it");
      Check(ChangeBlockLists("remove", "https://lists.example/mine.txt", &note) &&
                BlockListsState("", false).find("lists.example") == std::string::npos,
            "and it goes");
      Check(ChangeSetting("blockCookieBanners", "1") && BlockCookieBanners() && !CookieBannerScript().empty(),
            "cookie banners are hidden");
      Check(ChangeSetting("blockCookieBanners", "0") && !BlockCookieBanners(), "and shown");
      Check(ChangeSetting("searchEngine", "duckduckgo"), "the engine goes back");
      // Lookout: a rest on a same-site link, from the settings read again after each change.
      const std::string page = "https://news.example.com/", link = "https://news.example.com/story";
      const std::optional<LookoutStart> start = LookoutRest(page, link, LookoutPC{});
      Check(start && start->kind == "prerender_until_script" && start->limit == 2, "Lookout loads a resting link ahead");
      Check(!LookoutRest(page, link, LookoutPC{true}) && !LookoutRest(page, link, LookoutPC{false, true}) &&
                !LookoutRest(page, link, LookoutPC{false, false, true}),
            "never incognito, on battery saver or metered");
      Check(LookoutRest(page, link, LookoutPC{false, false, false, 92})->limit == 1, "one while memory is short");
      Check(!LookoutRest(page, "https://news.example.com/logout", LookoutPC{}), "never a link that signs out");
      Check(ChangeSetting("lookoutSite", page) && !LookoutOn(page) && !LookoutRest(page, link, LookoutPC{}),
            "Load Pages Early on This Site turns the site off");
      Check(ChangeSetting("lookoutSite", page) && LookoutOn(page), "and on again");
      const std::optional<LookoutStart> pressed = LookoutPress(page, link, LookoutPC{});
      Check(pressed && pressed->kind == "prerender", "a press prerenders a same-site link");
      Check(LookoutPress(page, "https://other.org/", LookoutPC{})->kind == "prefetch", "and prefetches another site's");
      const std::optional<LookoutAheadPage> typed = LookoutAhead("example.org", "navigate", "https://example.org/", LookoutPC{});
      Check(typed && typed->url == "https://example.org/" && typed->delay_ms == 150, "a whole address typed loads ahead");
      Check(!LookoutAhead("calm", "search", "https://duckduckgo.com/?q=calm", LookoutPC{}), "a search doesn't");
      Check(ChangeSetting("lookout", "0") && !LookoutRest(page, link, LookoutPC{}) && !LookoutPress(page, link, LookoutPC{}) &&
                !LookoutAhead("example.org", "navigate", "https://example.org/", LookoutPC{}),
            "the switch turns Lookout off");
      Check(ChangeSetting("lookout", "1") && LookoutOn(page), "and on");
      // The shield for new sites: a site never visited is shielded until the bar turns it off.
      Check(ShieldOn() && ShieldFor(page).shielded && ShieldFor(page).site == "example.com", "a new site is shielded");
      Check(ShieldFor("http://127.0.0.1:8080/").reason == "local" && !ShieldFor("http://127.0.0.1:8080/").shielded,
            "a page on this PC isn't");
      Check(ShieldFor("data:text/html,hi").site.empty(), "nor one of Argo's own");
      const bool changed = ChangeSetting("siteShieldSite", page);
      const ShieldDecision off = ShieldFor(link);
      Check(changed && off.reason == "siteOff", "the bar turns it off for the site");
      Check(ChangeSetting("siteShieldSite", page) && ShieldFor(link).shielded, "and on again");
      const std::string plan = LookoutPlanWith(std::string(), start ? start->kind : std::string(), link, 2);
      Check(plan == "prerender_until_script\t" + link, "a page's plan");
      Check(LookoutPlanWith(plan, std::string(), link, 2).empty(), "a link left goes from it");
      Check(LookoutScript(plan, "lab").find("speculationrules") != std::string::npos, "the page's rules");
    } else {
      Check(rows.empty() && !ChangeSetting("httpsOnly", "0"), "no settings without ArgoCore");
      Check(!LookoutRest("https://news.example.com/", "https://news.example.com/story", LookoutPC{}) &&
                LookoutScript("prerender_until_script\thttps://a.example/", "lab").empty(),
            "Lookout only with ArgoCore");
    }
  }

  // Copy URL as Markdown: the same link, without trackers only with ArgoCore.
  Check(MarkdownLink("", "Example Domain", "https://example.com/") == "[Example Domain](https://example.com/)",
        "a markdown link");
  Check(MarkdownLink("Docs", "Example Domain", link) == (require ? "[Docs](https://example.com/a?id=4#top)" : "[Docs](" + link + ")"),
        "a renamed tab's markdown link");

  // Copy URL as Quote: the same quote, without trackers only with ArgoCore.
  Check(QuoteLink("Example Domain", "https://example.com/") ==
            "\xE2\x80\x9C" "Example Domain\xE2\x80\x9D\nhttps://example.com/#:~:text=Example%20Domain",
        "a quote link");
  Check(QuoteLink("Docs", link) == "\xE2\x80\x9C" "Docs\xE2\x80\x9D\n" +
                                       std::string(require ? "https://example.com/a?id=4" : link.substr(0, link.find('#'))) +
                                       "#:~:text=Docs",
        "a quote link without trackers");
  Check(QuoteLink(" ", "https://example.com/").empty(), "nothing selected, no quote");

  // Picture in Picture and Pause All Media: the same notes and toasts either way.
  const std::string refused = "NotAllowedError: no";
  Check(PictureInPictureNote(&refused) == "refuses Picture in Picture: NotAllowedError: no", "a refused picture in picture");
  Check(PictureInPictureNote(nullptr) == "did not answer the Picture in Picture request", "an unanswered picture in picture");
  Check(PictureInPictureScript().find("requestPictureInPicture()") != std::string::npos, "the picture in picture script");
  Check(AutoPictureInPictureScript("https://a.example/").empty() == !require, "leaving a video tab, with ArgoCore only");
  Check(PauseMediaScript().find("el.pause()") != std::string::npos, "the pause script");
  Check(PauseMediaToast("2\t0\n0\t0\n3\t0") == "Paused 2 Tabs", "a pause toast");
  Check(PauseMediaToast("1\t0\n1\t1") == "Paused 1 Tab, 1 Kept Playing", "a pause toast with one kept playing");

  // Save Page As: the same names and formats either way.
  Check(SavePageName("What? a/b") == "What- a-b.mhtml", "a saved page's name");
  Check(SavePageName("") == "Page.mhtml", "an untitled saved page's name");
  Check(SavePageSingleFile("a.mhtml") && !SavePageSingleFile("a.HTM"), "a saved page's format");

  // New Incognito Window: the same commands and look either way.
  Check(!IncognitoAllows("newSpace") && !IncognitoAllows("spaceEngine:bing") && IncognitoAllows("newTab"),
        "the commands of an incognito window");
  const IncognitoLook look = IncognitoWindowLook();
  Check(look.title == "Incognito" && look.sidebar == kIncognitoSidebar && look.shown == kIncognitoShown &&
            look.ink == kIncognitoInk && look.secondary == kIncognitoSecondary && look.divider == kIncognitoDivider,
        "an incognito window's dark look");

  // Paste and Go: the same with ArgoCore or the C++ rules.
  {
    using Kind = PasteAndGoOutcome::Kind;
    Check(PasteAndGo(true, std::string("example.com")).kind == Kind::kPaste, "in a field it pastes");
    const PasteAndGoOutcome link = PasteAndGo(false, std::string(" example.com\n"));
    Check(link.kind == Kind::kAddress && link.line == "example.com", "a copied link opens");
    const PasteAndGoOutcome words = PasteAndGo(false, std::string("calm\nbrowsers"));
    Check(words.kind == Kind::kSearch && words.line == "calm browsers", "other text is searched");
    Check(PasteAndGo(false, std::nullopt).kind == Kind::kNothing, "nothing on the clipboard");
    Check(PasteAndGo(false, std::string("  ")).kind == Kind::kNothing, "only spaces");
  }

  // Tabs go into sidebar.json and come back in order, keeping their ids.
  std::vector<SavedTab> tabs = {{"", "https://a.example/", "A\tfirst"}, {"", "https://b.example/", "B"}};
  Check(SaveTodayTabs(tabs) == require, "tabs are saved only with ArgoCore");
  const std::vector<SavedTab> loaded = LoadTodayTabs();
  if (require) {
    Check(std::filesystem::exists(data / "sidebar.json"), "sidebar.json is written");
    Check(!std::filesystem::exists(data / "sidebar.json.tmp"), "no half-written file is left");
    Check(!tabs[0].id.empty() && !tabs[1].id.empty() && tabs[0].id != tabs[1].id,
          "saved tabs get their own ids");
    Check(loaded.size() == 2, "two tabs come back");
    if (loaded.size() == 2) {
      Check(loaded[0].url == "https://a.example/" && loaded[1].url == "https://b.example/",
            "in the order they were saved");
      Check(loaded[0].title == "A first", "a title stays on one line");
      Check(loaded[0].id == tabs[0].id && loaded[1].id == tabs[1].id, "with the ids given back");
    }
    // The first tab navigates, the second closes, a new one opens above.
    std::vector<SavedTab> next = {{"", "https://c.example/", "C"}, {tabs[0].id, "https://a.example/2", "A2"}};
    Check(SaveTodayTabs(next), "saved again");
    const std::vector<SavedTab> again = LoadTodayTabs();
    Check(again.size() == 2 && again[0].url == "https://c.example/" && again[1].id == tabs[0].id &&
              again[1].url == "https://a.example/2",
          "a kept tab keeps its item, a closed one leaves");
  } else {
    Check(loaded.empty(), "no tabs come back without ArgoCore");
    Check(!std::filesystem::exists(data / "sidebar.json"), "nothing is written without ArgoCore");
  }

  // The command bar: without ArgoCore only what was typed; with it, history and tabs ranked.
  {
    const BarResult bare = CommandBarRows("how tall", {}, std::nullopt);
    Check(!bare.rows.empty() && bare.rows[0].kind == "search" &&
              bare.rows[0].url == NavigationFor("how tall", engine),
          "a search is the first row for words");
    RecordVisit("https://example.com/", "Example Domain");
    RecordTyped("https://example.com/");
    RecordTitle("https://example.com/", "Example");
    SaveHistory();
    const std::vector<BarTab> tabs = {{"https://shown.example/", "Shown", 0},
                                      {"https://www.argo-tab.example/x/", "Argo tab", 30}};
    const BarResult typed = CommandBarRows("exam", tabs, 0);
    const BarResult tab = CommandBarRows("argo tab", tabs, 0);
    if (!require) Check(VisitedPages(1000).empty(), "View History lists nothing without ArgoCore");
    if (require) {
      Check(std::filesystem::exists(data / "history.json"), "history.json is written");
      const std::vector<HistoryRow> visited = VisitedPages(1000);
      Check(!visited.empty() && visited[0].url == "https://example.com/" && visited[0].title == "Example" &&
                visited[0].visited > 1700000000,
            "View History lists the visit, with its latest title");
      Check(VisitedPages(0).empty(), "and no more than asked for");
      // Clear History…'s last hour takes the visit just made, and the history.json kept on disk with it.
      const std::vector<std::pair<int, std::string>> choices = ClearHistoryChoices();
      Check(choices.size() == 5 && choices[0] == std::make_pair(0, std::string("Last hour")) &&
                choices[4].second == "All time",
            "Clear History offers Chrome's times");
      Check(ClearHistory(42) == -1, "a time Chrome hasn't is refused");
      Check(typed.completion == "example.com", "a typed site completes: " + typed.completion);
      Check(!typed.rows.empty() && typed.rows[0].kind == "history" &&
                typed.rows[0].url == "https://example.com/" && typed.rows[0].title == "Example",
            "its row leads, with its latest title");
      Check(typed.rows.size() > 1 && typed.rows[1].kind == "search", "then what was typed");
      Check(!tab.rows.empty() && tab.rows[0].kind == "search", "words lead with the search");
      bool found = false;
      for (const BarRow& row : tab.rows) found |= row.kind == "tab" && row.tab == std::optional<size_t>(1);
      Check(found, "an open tab is offered by its place");
      for (const BarRow& row : CommandBarRows("shown", tabs, 0).rows)
        Check(row.kind != "tab", "the shown tab isn't offered");
      // A closed tab goes to archive.json, the bar offers it, and it comes back.
      ArchiveTab("https://zephyr.test/closed", "Zephyr closed", "", "", "manual");
      ArchiveTab("argo://start", "New Tab", "", "", "manual");
      Check(std::filesystem::exists(data / "archive.json"), "archive.json is written");
      bool offered = false;
      for (const BarRow& row : CommandBarRows("zephyr", {}, std::nullopt).rows)
        offered |= row.kind == "archived" && row.url == "https://zephyr.test/closed";
      Check(offered, "the bar offers a closed tab");
      const auto last = RestoreLastClosedTab();
      Check(last && last->first == "https://zephyr.test/closed" && last->second == "Zephyr closed",
            "Restore Last Closed Tab brings back the newest");
      Check(!RestoreLastClosedTab(), "a start page wasn't kept");
      // View Archive… lists the archive newest first; Clear Archive empties it, file and all.
      ArchiveTab("https://zephyr.test/one", "One", "", "", "manual");
      ArchiveTab("https://zephyr.test/two", "Two", "", "", "manual");
      const std::vector<HistoryRow> archived = ArchivedTabs(1000);
      Check(archived.size() == 2 && archived[0].url == "https://zephyr.test/two" && archived[1].title == "One" &&
                archived[0].visited > 0,
            "View Archive lists the closed tabs, newest first");
      Check(ArchivedTabs(1).size() == 1, "at most as many as asked");
      Check(RestoreArchived("https://zephyr.test/one") && ArchivedTabs(1000).size() == 1,
            "a tab picked on the page leaves the archive");
      Check(ClearArchive() == 1 && ArchivedTabs(1000).empty() && !RestoreLastClosedTab(), "Clear Archive empties it");
      {
        std::ifstream file(data / "archive.json");
        const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        Check(text.find("zephyr") == std::string::npos, "and archive.json");
      }
      // The search engine's suggestions fill the bar once they're in.
      Check(SearchSuggestURL("argo ship").rfind("https://", 0) == 0, "words are asked about");
      Check(SearchSuggestURL("https://example.com/").empty(), "an address isn't");
      const std::string answer = "[\"argo ship\",[\"argo ship model\",\"argo ship myth\"]]";
      Check(SearchSuggestionsAnswered("argo ship", &answer) == 2, "the answer is read");
      const BarResult suggested = CommandBarRows("argo ship", {}, std::nullopt);
      Check(suggested.rows.size() == 3 && suggested.rows[1].title == "argo ship model" &&
                suggested.rows[1].kind == "search",
            "they follow what was typed");
      // Peek: a pinned tab's link to another site opens over it.
      Check(PeekOpens("https://b.example/", "https://a.example/", kPeekPinned), "a pinned tab peeks at another site");
      Check(!PeekOpens("https://b.example/", "https://a.example/", 0), "a Today tab goes there");
      Check(PeekCardIn(1000, 800).width == 800, "the card leaves the page in sight");
      // Sleeping tabs: a page out of sight past the time given is asked, the shown one isn't.
      const SleepPass pass = TabSleepPass({{-1, "", "https://a.example/"}, {30, "", "https://b.example/"},
                                           {30, "loading", "https://c.example/"}}, 40, -1, 5);
      Check(!pass.swept && pass.asked.size() == 1 && pass.asked[0].index == 1 && pass.asked[0].reason == "timer",
            "a tab out of sight sleeps");
      Check(TabSleepProbe("mark:", 2).find("mark:2") != std::string::npos, "its page is asked first");
      Check(TabSleepRefusal("{\"metrics\":[{\"name\":\"RTCPeerConnections\",\"value\":2}]}") == "call", "a call keeps it awake");
      Check(!KeepsActive("https://a.example/"), "no site is kept active until asked");
      // Tab's scopes: what the text offers, and the rows once the bar is in one.
      const BarResult offer = CommandBarRows("youtu", {}, std::nullopt);
      Check(offer.scope && offer.scope->id == "site:youtube.com" && offer.scope->name == "YouTube" &&
                offer.scope->color == "#FF0000", "a site's name offers its search");
      Check(offer.completion.find('\t') == std::string::npos, "beside the completion");
      Check(!suggested.scope, "words offer none");
      const BarResult scoped = CommandBarRows("cats", {}, std::nullopt, {}, {}, offer.scope ? offer.scope->id : "");
      Check(scoped.rows.size() == 1 && scoped.rows[0].url == "https://www.youtube.com/results?search_query=cats",
            "which searches the site");
      Check(!CommandBarRows("", {}, std::nullopt, {}, {}, ActionsScope().id).rows.empty(), "the actions list with nothing typed");
      ResetSearchSuggestions();
      Check(CommandBarRows("argo ship", {}, std::nullopt).rows.size() == 1, "and go when the bar closes");
      // Clear History…, the last hour: the visit and a tab closed just now go, from memory and from the files.
      ArchiveTab("https://zephyr.test/cleared", "Zephyr cleared", "", "", "manual");
      Check(ClearHistory(0) >= 1, "the last hour's pages are cleared");
      Check(VisitedPages(1000).empty(), "View History lists none of them");
      Check(!RestoreLastClosedTab(), "nor is the tab closed in it kept");
      std::ifstream cleared(data / "history.json");
      const std::string kept((std::istreambuf_iterator<char>(cleared)), std::istreambuf_iterator<char>());
      Check(kept.find("example.com") == std::string::npos, "history.json no longer has it");
    } else {
      Check(SearchSuggestURL("argo ship").empty(), "nothing is asked without ArgoCore");
      ArchiveTab("https://zephyr.test/closed", "Zephyr closed", "", "", "manual");
      Check(!RestoreLastClosedTab(), "no archive without ArgoCore");
      Check(ArchivedTabs(1000).empty() && ClearArchive() == 0, "nor an archive page");
      Check(typed.completion.empty() && typed.rows.size() == 1 && typed.rows[0].kind == "search",
            "without ArgoCore only the typed row");
      Check(!std::filesystem::exists(data / "history.json"), "no history without ArgoCore");
      Check(ClearHistoryChoices().empty() && ClearHistory(4) == -1, "nothing to clear without ArgoCore");
    }
  }

  // Open folders, kept in windows.json beside what the Mac keeps there.
  if (require) {
    const std::filesystem::path windows = data / "windows.json";
    std::filesystem::remove(windows);
    Check(LoadExpandedFolders().empty(), "no folder is open without windows.json");
    { std::ofstream(windows) << "{\"sidebarWidth\": 280}"; }
    Check(SaveExpandedFolders({"0F000000-0000-0000-0000-0000000000F1"}), "open folders are saved");
    Check(LoadExpandedFolders() == std::set<std::string>{"0F000000-0000-0000-0000-0000000000F1"}, "and read back");
    std::ifstream kept(windows);
    const std::string text((std::istreambuf_iterator<char>(kept)), std::istreambuf_iterator<char>());
    Check(text.find("sidebarWidth") != std::string::npos, "the rest of windows.json stays");
  }
  // Collapsed pinned sections, kept in windows.json with ArgoCore; and what a collapsed one lists.
  Check(LoadCollapsedPinned().empty(), "no pinned section is collapsed at first");
      Check(LinkDestinationFor("https://example.com/").kind == LinkDestination::kLittleWindow,
            "a link from another app opens in a Little Window by default");
      if (ArgoCoreLoaded()) {
        Check(LinkDestinationFor("https://meet.google.com/x").kind == LinkDestination::kRecentSpace,
              "a call opens in the space in use (the Mac's seeded route)");
      }
      {
        const PrivacySnapshotRows rows = PrivacySnapshotFor("https://example.org/a", true);
        Check(rows.host == "example.org" && rows.details.size() == 3 && rows.details[0].second == "HTTPS" &&
                  rows.details[2].second == "Private",
              "Privacy Snapshot names the host and the page's rows");
        Check(rows.preferences.size() == (ArgoCoreLoaded() ? 2u : 0u),
              "and its privacy preferences with ArgoCore (filter lists, prefer HTTPS)");
        Check(PrivacySnapshotFor("data:text/html,x", false).host == "Browser page", "a built-in page has no host");
      }
      {
        // The sign-in guard: a site that looks like nothing in the history and pins held is left alone (the
        // verdicts themselves are ArgoCoreC's SignInGuardTests).
        Check(!LookalikeFor("wikipedia.org") && !LookalikeFor(""), "a site that looks like none has no warning");
        Check(ArgoCoreLoaded() == (SignInWatchScript().find("focusin") != std::string::npos),
              "the focus watch comes from ArgoCore");
        Check(DevToolsScript("console", true) ==
                  (ArgoCoreLoaded() ? "InspectorFrontendAPI.showPanel('console')" : ""),
              "the console's panel comes from ArgoCore");
        Check(DefaultBrowserFor(true, false).step == "choose" && DefaultBrowserFor(false, false).step == "install" &&
                  DefaultBrowserFor(true, true).step == "already",
              "Set as Default Browser's step");
        Check(DefaultBrowserFor(true, false).settings ==
                  (ArgoCoreLoaded() ? "ms-settings:defaultapps?registeredAppUser=Argo" : ""),
              "and Windows' Default apps page on Argo from ArgoCore");
        // Check for Updates: a newer release on the feed's host downloads; nothing updates without ArgoCore.
        {
          const std::string sha(64, 'a');
          const UpdateCheck check = CheckUpdateFeed(
              "{\"version\": \"0.2.0\", \"setup\": \"https://github.com/a/ArgoSetup.exe\", \"sha256\": \"" + sha + "\"}",
              "https://github.com/a/argo-update.json", "0.1.0");
          Check(ArgoCoreLoaded() ? check.step == "newer" && check.version == "0.2.0" && check.sha256 == sha
                                 : check.step == "unreadable",
                "a newer release is found with ArgoCore");
          Check(UpdateDownloaded("0.2.0", sha, sha).step == (ArgoCoreLoaded() ? "ready" : "failed"),
                "and kept when its hash matches");
          Check(UpdateDownloaded("0.2.0", sha, std::string(64, 'b')).step == (ArgoCoreLoaded() ? "mismatch" : "failed"),
                "and not when it doesn't");
          Check(UpdateDue(0, 1) == ArgoCoreLoaded(), "Argo checks on its own only with ArgoCore");
        }
        {
          const BlankLook blank = BlankWindowLook();
          Check(blank.title == "This Window" && (blank.sidebar.size() == 7) == ArgoCoreLoaded(),
                "a Blank Window says This Window, in its own tint with ArgoCore");
          Check(CleanLanguages("da; en-GB") == (ArgoCoreLoaded() ? "da,en-GB" : ""), "typed languages are cleaned");
          Check(StrongholdShields("https://example.com/") && StrongholdShields("http://127.0.0.1:8080/") &&
                    !StrongholdShields("argo://settings"),
                "Stronghold shields every site, with or without ArgoCore");
          Check(StrongholdWindowLook().title == "Stronghold" && StrongholdWindowLook().sidebar == "#1C2541",
                "Stronghold is Midnight");
        }
        // The Library: its pages (Boosts only with ArgoCore, which keeps them), and Media's pictures and videos newest
        // first, with or without ArgoCore.
        Check(LibraryPages().size() == (require ? 5u : 4u) && LibraryPages()[1].id == "media" &&
                  LibraryPages()[1].many == "files" && (!require || LibraryPages()[4].id == "boosts"),
              "the Library has downloads, media, archived tabs and spaces, and boosts with ArgoCore");
        Check(LibraryFolders().size() == 4, "Media reads every folder by default");
        {
          const std::vector<MediaFile> shown = LibraryMedia(
              {{"/d/a.txt", 500}, {"/d/old.png", 100}, {"/d/clip.MP4", 300}, {"/d/.dot.png", 400}, {"/d/old.png", 100}},
              10);
          Check(shown.size() == 2 && shown[0].path == "/d/clip.MP4" && shown[0].video && shown[1].path == "/d/old.png" &&
                    !shown[1].video,
                "Media shows pictures and videos once, newest first");
          Check(LibraryMedia({{"/d/a.png", 1}, {"/d/b.png", 2}}, 1).size() == 1, "Media shows at most its limit");
        }
        // Task Manager: the browser first, then by memory, with or without ArgoCore's words.
        {
          const auto [summary, rows] = TaskManagerRows({{7, 5, "Tab: Example Domain", 1.0, 8, 52000000, true},
                                                        {1, 1, "Browser", 3.0, 8, 120000000, true}});
          Check(rows.size() == 2 && summary.rfind("2 processes, ", 0) == 0,
                "Task Manager counts the processes");
          Check(ArgoCoreLoaded() ? rows[0].id == 1 && rows[1].title == "Example Domain" && rows[1].memory == "52.0 MB"
                                 : rows[0].id == 7,
                "Task Manager lists the browser first, by memory");
          Check(!rows[ArgoCoreLoaded() ? 0 : 1].killable, "the browser can't be ended");
        }
        // Third parties wait: another site's embed waits, and its box's release key comes off.
        Check(ArgoCoreLoaded() == ThirdPartiesWaitOn("https://news.example/"), "embeds wait only with ArgoCore");
        Check(HeldEmbed("https://www.youtube.com/embed/x", "https://news.example/") == (ArgoCoreLoaded() ? "YouTube" : ""),
              "a video from another site waits");
        Check(HeldEmbed("https://ads.example/frame", "https://news.example/").empty(), "other frames don't");
        // The box's own key, new each run; the Mac's fixed one is no longer taken.
        const std::string box = ThirdPartiesScript();
        const size_t at = box.find("set('argo-embed-go-");
        const std::string release = at == std::string::npos ? "argo-embed-go" : box.substr(at + 5, box.find('\'', at + 5) - at - 5);
        Check(ReleasedEmbed("https://www.youtube.com/embed/x?" + release + "=1") ==
                  (ArgoCoreLoaded() ? "https://www.youtube.com/embed/x" : ""),
              "the release key comes off");
        Check(ReleasedEmbed("https://www.youtube.com/embed/x?argo-embed-go=1").empty(), "a key a page knows doesn't");
        Check(ArgoCoreLoaded() == (ThirdPartiesScript().find("Click to load") != std::string::npos),
              "the box comes from ArgoCore");
        Check(ArgoCoreLoaded() == (PasswordWatchScript(false).find("typed:") != std::string::npos),
              "the password watch comes from ArgoCore");
        if (ArgoCoreLoaded()) {
          // Kept as a hash in password-checks.json for a familiar site, a warning for the same one elsewhere.
          const PasswordAnswer kept = PasswordTyped("https://www.paypal.com/signin", "correct horse", true);
          std::ifstream file(data / "password-checks.json");
          const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
          Check(kept.saved && kept.save_failed.empty() && text.find("paypal.com") != std::string::npos &&
                    text.find("correct horse") == std::string::npos,
                "a typed password is kept as a salted hash only");
          const PasswordAnswer reused = PasswordTyped("http://paypal.lvh.me/signin", "correct horse", false);
          Check(reused.reused && reused.other_site == "paypal.com" && reused.ok == "OK",
                "the same password on another site is a reuse");
          Check(!PasswordTyped("http://paypal.lvh.me/signin", "another password", false).reused,
                "another password isn't");
        } else {
          Check(!PasswordTyped("https://paypal.com/", "correct horse", true).saved, "without ArgoCore nothing is kept");
        }
      }
      if (ArgoCoreLoaded()) {
        Check(!LoadLittleSize() && SaveLittleSize(1100, 760) && LoadLittleSize() == std::make_pair(1100, 760),
              "Little Window's size is kept in windows.json");
      } else {
        Check(!LoadLittleSize() && !SaveLittleSize(1100, 760), "without ArgoCore, Little Window's size isn't kept");
      }
  Check(SaveCollapsedPinned({"A0000000-0000-0000-0000-000000000001"}) == require, "collapsed sections are kept only with ArgoCore");
  Check(LoadCollapsedPinned().size() == (require ? 1u : 0u), "and read back");
  if (require) {
    Check(SaveCollapsedPinned({}) && LoadCollapsedPinned().empty(), "expanded again");
    Check(LoadExpandedFolders() == std::set<std::string>{"0F000000-0000-0000-0000-0000000000F1"},
          "the open folders stay beside them");
  }
  Check(PinnedListed("t2", "t4", {"t1", "t2", "t3", "t4"}) == std::vector<std::string>{"t2", "t4"},
        "a collapsed section lists the open row and the last one, in order");
  Check(PinnedListed("", "", {"t1"}).empty() && PinnedListed("f9", "", {"t1"}).empty(), "and nothing else");
  Check(!PinnedHome("A0000000-0000-0000-0000-0000000000FF"), "an unknown tab has no pinned home");
  Check(!SetPinnedHome("A0000000-0000-0000-0000-0000000000FF", nullptr), "nor one to change");
  {
    const auto refs = SplitReferences({{"", "Example Domain", "https://example.com/"}, {"Docs", "Example", "https://example.org/"}});
    Check(require ? refs && refs->first == "Copied 2 split links" &&
                        refs->second == "- [Example Domain](<https://example.com/>)\n- [Docs](<https://example.org/>)"
                  : !refs,
          "a split copies as Markdown with ArgoCore");
    Check(!SplitReferences({{"", "Blank", "about:blank"}, {"", "x", "chrome://settings"}}), "and nothing it may not share");
  }

  // Hide Sidebar is kept in windows.json with ArgoCore; without it the sidebar always shows.
  Check(SidebarShown(), "the sidebar shows at first");
  Check(SaveSidebarShown(false) == require, "hiding it is kept only with ArgoCore");
  Check(SidebarShown() == !require, "and read back");
  if (require) {
    Check(LoadExpandedFolders() == std::set<std::string>{"0F000000-0000-0000-0000-0000000000F1"},
          "the open folders stay beside it");
    Check(SaveSidebarShown(true) && SidebarShown(), "shown again");
  }

  // The open windows, kept in windows.json and opened again at launch; without ArgoCore one window.
  {
    const std::vector<WindowPlace> none = WindowsToRestore({"A0000000-0000-0000-0000-000000000001"}, 1080);
    Check(none.size() == 1 && none[0].space == "A0000000-0000-0000-0000-000000000001" && !none[0].frame,
          "one window on the first space at first");
    WindowPlace front{"F0000000-0000-0000-0000-000000000001", "A0000000-0000-0000-0000-000000000002",
                      std::array<int, 4>{100, 60, 1280, 820}, false, true};
    WindowPlace behind{"F0000000-0000-0000-0000-000000000002", "A0000000-0000-0000-0000-000000000001",
                       std::nullopt, true, false};
    Check(SaveOpenWindows({front, behind}, 1080) == require, "the windows are kept only with ArgoCore");
    const std::vector<WindowPlace> back =
        WindowsToRestore({"A0000000-0000-0000-0000-000000000001", "A0000000-0000-0000-0000-000000000002"}, 1080);
    if (require) {
      Check(back.size() == 2 && back[0].id == front.id && back[1].id == behind.id, "both come back, in order");
      Check(back[0].space == front.space && back[0].frame == front.frame && !back[0].sidebar && back[0].maximized,
            "the first where it was, without its sidebar, maximized");
      Check(back[1].space == behind.space && !back[1].frame && back[1].sidebar, "the second on its space");
      Check(LoadExpandedFolders() == std::set<std::string>{"0F000000-0000-0000-0000-0000000000F1"},
            "the open folders stay beside them");
    } else {
      Check(back.size() == 1, "one window without ArgoCore");
    }
  }

  // Developer Mode: localhost by itself, another site by the bar's switch.
  if (require) {
    Check(DeveloperSubtitle("http://localhost:3000/") == "localhost:3000", "localhost is in Developer Mode");
    Check(DeveloperSubtitle("https://example.com/").empty() && ChangeSetting("developerSite", "https://example.com/") &&
              DeveloperSubtitle("https://example.com/") == "example.com",
          "the bar's switch puts a site in it");
    Check(ChangeSetting("developerSite", "https://example.com/") && DeveloperSubtitle("https://example.com/").empty(),
          "and takes it out again");
  } else {
    Check(DeveloperSubtitle("http://localhost:3000/").empty(), "no Developer Mode without ArgoCore");
  }

  // Ask About This Page: off until Settings turns it on, then the page's passages for what it read.
  {
    const std::string url = "https://example.org/marsh";
    const std::string read =
        "{\"result\":{\"type\":\"object\",\"value\":{\"url\":\"https://example.org/marsh\",\"title\":\"Silver Marsh\","
        "\"text\":\"Silver Marsh is recovering after a decade of drainage.\\nBird counts doubled across Silver Marsh "
        "during the first spring.\",\"contentType\":\"text/html\",\"truncated\":false}}}";
    if (require) {
      Check(AskCanOffer(url, false) && !AskCanOffer(url, true) && !AskCanOffer("data:text/html,x", false),
            "the page assistant is offered on web pages outside incognito");
      Check(AskScript().find("document.contentType") != std::string::npos, "the reading script");
      Check(Ask(read, url, std::string("bird counts"), false).find("\"state\":\"off\"") != std::string::npos,
            "off until Settings turns it on");
      Check(ChangeSetting("askOnPage", "1"), "Settings turns it on");
      const std::string asked = Ask(read, url, std::string("How did bird counts change?"), false);
      Check(asked.find("\"state\":\"ok\"") != std::string::npos &&
                asked.find("Bird counts doubled across Silver Marsh during the first spring.") != std::string::npos &&
                asked.find("recovering") == std::string::npos,
            "a question gets its matching passage");
      Check(Ask(read, url, std::nullopt, false).find("Key passages") != std::string::npos, "a summary");
      // With Windows' model: the Mac's prompt goes to argo-model.exe, and only the page's own quotes come back.
      const std::string request = AskModelRequest(read, url, std::string("How did bird counts change?"), false,
                                                  std::nullopt, 3072);
      Check(request.find("\"state\":\"ok\"") != std::string::npos && request.find("CURRENT QUESTION:") != std::string::npos &&
                request.find("\"schema\"") != std::string::npos,
            "the model's request has the Mac's prompt and a schema");
      const std::string answered = AskModelAnswer(
          request, R"({"excerpts":["Bird counts doubled across Silver Marsh during the first spring.","Made up."],)"
                   R"("answer":"They doubled.","keyAnswer":"doubled"})");
      Check(answered.find("\"model\":true") != std::string::npos && answered.find("Made up.") == std::string::npos &&
                answered.find("Bird counts doubled across Silver Marsh") != std::string::npos,
            "the model's answer keeps only quotes from the page");
      Check(AskModelAnswer(request, "not json").find("\"state\":\"invalid\"") != std::string::npos,
            "a broken answer isn't shown");
      Check(ChangeSetting("askOnPage", "0"), "and off again");
      Check(TidyTitleRequest("Climate - BBC News", "https://www.bbc.com/news", "English", false).find("\"off\"") !=
                std::string::npos,
            "Tidy Tab Titles is off until Settings turns it on");
      Check(ChangeSetting("tidyTabTitles", "1"), "Settings turns Tidy Tab Titles on");
      Check(TidyTitleRequest("Climate - BBC News", "https://www.bbc.com/news", "English", false).find("(site: bbc.com)") !=
                std::string::npos,
            "a pinned tab's request has the Mac's prompt");
      Check(TidyTitleName(R"({"filtered":"Climate news","rewritten":"Climate"})", "Climate - BBC News", 30) ==
                "Climate news",
            "the longest name that fits");
      Check(ChangeSetting("tidyTabTitles", "0"), "and off again");
      Check(ChangeSetting("tidyDownloads", "1"), "Settings turns Tidy Downloads on");
      Check(TidyDownloadRequest("image.png", "Card feedback - Gmail", "https://mail.google.com/", "", "English")
                    .find("Source domain: 'mail.google.com'") != std::string::npos,
            "a download's request has Arc's prompt");
      Check(TidyDownloadName(R"({"newName":"Card feedback"})", "image.png") == "Card feedback.png",
            "its new name keeps the extension");
      Check(ChangeSetting("tidyDownloads", "0"), "and off again");
      // Tidy Tabs: offered with six Today tabs, asked about the loose ones, and the answer makes groups.
      Check(ChangeSetting("tidyTabs", "1"), "Settings turns Tidy Tabs on");
      const std::vector<std::string> six = {"t1", "t2", "t3", "t4", "t5", "t6"};
      Check(TidyTabsOffers(6, six, std::nullopt) && !TidyTabsOffers(5, {"t1"}, std::nullopt),
            "Tidy is offered from six Today tabs");
      Check(!TidyTabsOffers(6, {"t1", "t2"}, std::vector<std::string>{"t1", "t2"}) &&
                TidyTabsOffers(6, {"t1", "t9"}, std::vector<std::string>{"t1", "t2"}),
            "and again only for a tab the last run didn't see");
      const std::string tidy = TidyTabsRequest(
          {"t1\tOwl facts\thttps://owls.example/", "t2\tHeron facts\thttps://herons.example/"}, {"g1\tBirds"},
          std::nullopt);
      Check(tidy.find("\"state\":\"ok\"") != std::string::npos && tidy.find("\"schema\"") != std::string::npos &&
                tidy.find("Owl facts") != std::string::npos,
            "the request names Today's loose tabs");
      const std::string tidy_plan =
          TidyTabsPlan(tidy, R"({"assignments":[{"tab":0,"group":"Birds"},{"tab":1,"group":"Birds"}]})");
      Check(tidy_plan.find("\"joins\"") != std::string::npos && tidy_plan.find("\"g1\"") != std::string::npos,
            "a group Today has takes the tabs its name gets");
      Check(TidyTabsPlan(tidy, "not json").find("\"invalid\"") != std::string::npos, "a broken answer makes no plan");
      Check(ChangeSetting("tidyTabs", "0"), "and off again");
      // Instant Links: off until Settings turns it on; the model's plan, or the phrase as typed without one.
      Check(InstantLinksRequest("barbie trailer").find("\"off\"") != std::string::npos, "Instant Links is off at first");
      Check(ChangeSetting("instantLinks", "1"), "Settings turns Instant Links on");
      Check(InstantLinksRequest("barbie trailer").find("\"prompt\":\"barbie trailer\"") != std::string::npos,
            "the request is what was typed");
      Check(InstantLinksPlan("", "a few lasagna recipes").find("\"fellBack\":true") != std::string::npos,
            "without an answer the phrase is searched");
      Check(InstantLinksPage("pizza").rfind("https://www.google.com/search?q=pizza", 0) == 0 &&
                InstantLinksScript(2).find("#main") != std::string::npos,
            "Google's page and the script that reads it");
      Check(InstantLinksResults(R"({"links":["https://a.example/","https://maps.google.com/"],"blocked":false})", 3)
                    .find("maps.google") == std::string::npos,
            "Google's own links are left out");
      Check(ChangeSetting("instantLinks", "0"), "and off again");
      // 5-Second Previews: off until Settings turns it on; Shift or Arc's sites open a card; never this PC.
      Check(!LinkPreviewMayOpen("https://example.com/", true), "5-Second Previews is off at first");
      Check(ChangeSetting("fiveSecondPreviews", "1"), "Settings turns 5-Second Previews on");
      Check(LinkPreviewMayOpen("https://example.com/", true) && !LinkPreviewMayOpen("https://example.com/", false) &&
                LinkPreviewMayOpen("https://news.ycombinator.com/", false),
            "a card opens with Shift, or on Arc's sites");
      Check(LinkPreviewKind("https://marsh.example/", "https://example.com/", true, false) == "summary" &&
                LinkPreviewKind("http://192.168.1.1/", "https://example.com/", true, false).empty(),
            "a link elsewhere gets the summary, the local network none");
      Check(LinkPreviewTarget("http://127.0.0.1/", "", false).empty() &&
                LinkPreviewTarget("/b", "https://marsh.example/a", false) == "https://marsh.example/b",
            "each fetch hop is checked");
      const std::string marsh = "<title>Silver Marsh</title><p>Bird counts doubled across Silver Marsh during spring.</p>"
                                "<p>The team restored the flow of water and planted rushes.</p>";
      Check(LinkPreviewRequest("https://marsh.example/", marsh, "", "English", false).find("Bird counts") !=
                std::string::npos,
            "the request has the page's text");
      Check(LinkPreviewCard("https://marsh.example/", "Silver Marsh", LinkPreviewFake(marsh)).find("\"ok\"") !=
                std::string::npos,
            "an answer makes a card");
      Check(LinkPreviewPage("none", "https://marsh.example/", "").find("No preview available") != std::string::npos,
            "no answer says so");
      Check(ChangeSetting("fiveSecondPreviews", "0"), "and off again");
      Check(TidyTabsRequest({"t1\tOwl\thttps://owls.example/"}, {}, std::nullopt).find("\"off\"") != std::string::npos &&
                !TidyTabsOffers(6, six, std::nullopt),
            "off, it is neither offered nor asked");
      Check(AskModelRequest(read, url, std::string("x"), false, std::nullopt, 3072).find("\"state\":\"off\"") !=
                std::string::npos,
            "and the model isn't asked");
    } else {
      Check(!AskCanOffer(url, false) && Ask(read, url, std::nullopt, false).empty(), "no page assistant without ArgoCore");
      Check(AskModelRequest(read, url, std::nullopt, false, std::nullopt, 3072).empty(), "nor the model");
      Check(!TidyTabsOffers(6, {"t1"}, std::nullopt) && TidyTabsRequest({"t1\tA\thttps://a.example/"}, {}, std::nullopt).empty(),
            "nor Tidy Tabs");
      Check(InstantLinksRequest("x").empty() && InstantLinksPlan("", "x").empty(), "nor Instant Links");
      Check(!LinkPreviewMayOpen("https://example.com/", true) && LinkPreviewKind("https://a.example/", "", true, false).empty(),
            "nor 5-Second Previews");
    }
  }

  // Secure DNS and spell check: the engine's own settings as two rows of the page, and what each change writes.
  if (require) {
    const std::vector<SettingRow> engine = EngineSettingsRows(EngineSettings{"secure", "https://dns.quad9.net/dns-query", false, false});
    Check(engine.size() == 2 && engine[0].key == "secureDNS" && engine[0].value == "p2" && engine[1].key == "spellCheck" &&
              engine[1].value == "0" && engine[0].options.size() == 8,
          "Secure DNS and spell check rows");
    const auto google = SecureDNSChange("p0");
    Check(google && google->first == "secure" && google->second == "https://dns.google/dns-query{?dns}" &&
              SecureDNSChange("automatic")->first == "automatic" && !SecureDNSChange("custom"),
          "Secure DNS changes");
    Check(SpellCheckChange("0") == false && SpellCheckChange("1") == true && !SpellCheckChange("x"), "spell check changes");
    Check(SecureDNSLine("automatic", "") == "automatic, no provider (system resolver)", "the log's Secure DNS line");
  } else {
    Check(EngineSettingsRows(EngineSettings{}).empty() && !SecureDNSChange("off"), "no engine rows without ArgoCore");
  }

  // Page Lens: the lens in the middle of the page, moved by a key, and the capture for it.
  if (require) {
    const std::optional<LensRect> lens = PageLensPlace(400, 300, 800, 600);
    Check(lens && lens->x == 288 && lens->y == 248 && lens->width == 224 && lens->height == 104, "the lens in the middle");
    const std::optional<LensRect> left = lens ? PageLensKey(*lens, "ArrowLeft", false, 800, 600) : std::nullopt;
    Check(left && left->x == 276 && !PageLensKey(*lens, "Enter", false, 800, 600), "an arrow key moves it");
    const std::optional<LensCapture> capture = PageLensCapture(*lens, 800, 600, "[0,200,800,600,1.5]", 1.5);
    Check(capture && capture->sample.x == 256 && capture->clip.y == 416 && capture->scale == 1.75 &&
              !PageLensCapture(*lens, 800, 600, "null", 1),
          "the capture is the sample in document pixels");
    Check(PageLensAllows("https://example.com/", false) && !PageLensAllows("https://example.com/", true) &&
              PageLensPage(224, 104, "m1").find("argoLens") != std::string::npos &&
              PageLensMetricsScript().find("visualViewport") != std::string::npos,
          "its page and script");
  } else {
    Check(!PageLensAllows("https://example.com/", false) && !PageLensPlace(1, 1, 800, 600), "no Page Lens without ArgoCore");
  }

  // The menu of a right click, a click with a key held, and a site's icon file.
  if (require) {
    PageMenuPlace place;
    place.page = "https://a.example/";
    place.link = "https://b.example/x&y";
    const std::vector<PageMenuRow> rows = PageMenuRows(place);
    Check(rows.size() == 9 && rows[0].id == "linkTab" && rows[0].title == "Open Link in New Tab" && rows[0].enabled &&
              rows[4].id.empty() && rows[8].id == "inspect",
          "a link's menu");
    Check(LinkClick(4, true, false) == "behind" && LinkClick(1, true, false) == "page", "a Ctrl-click opens a tab behind");
    Check(SiteIconFile("https://A.example/x") == "a.example.png" && SiteIconFile("about:blank").empty(), "a site's icon file");
    Check(SearchFor("marsh birds").find("marsh") != std::string::npos, "the menu's search");
  } else {
    Check(PageMenuRows({}).empty() && LinkClick(4, true, false) == "behind" && SiteIconFile("https://a.example").empty(),
          "the engine's menu without ArgoCore");
  }

  // What a page asks its browser for.
  if (require) {
    const PageQuestion camera = AskMedia("https://meet.example.com/", 3);
    Check(camera.title == "meet.example.com wants to use your camera and microphone" && camera.yes == "Allow" &&
              camera.no == "Block" && camera.detail.empty(),
          "a page asks for the camera");
    Check(AskPermission("https://a.example", 1 << 8).title == "a.example wants to use your location", "and a location");
    Check(!AskSignIn("a.example", 443, false, "https://a.example/x", "").title.empty() &&
              AskSignIn("b.example", 443, false, "https://a.example/x", "").title.empty(),
          "only the page's own server asks for a sign-in");
    Check(AppLinkKind("zoommtg://x") == "ask" && AppLinkKind("https://a.example") == "page" &&
              AppLinkHanded("ms-msdt:x").empty() && AskOpenApp("Zoom", "https://zoom.us/j/1").title == "Open Zoom?",
          "links to other apps");
  } else {
    Check(AskMedia("https://a.example", 3).title.empty() && AppLinkKind("zoommtg://x") == "page" &&
              !FullScreenNotice("").empty(),
          "nothing asked without ArgoCore");
  }

  // A page that stopped or doesn't answer, and the menu of Back.
  {
    const PageQuestion hung = AskPageTrouble("https://a.example/", kPageHung);
    Check(hung.yes == "Reload" && hung.no == "Wait" && AskPageTrouble("https://a.example/", 2).no == "Not Now",
          "a page in trouble is asked about, with or without ArgoCore");
    const std::string history =
        R"({"currentIndex": 1, "entries": [{"id": 4, "url": "https://a.example/", "title": "A"},)"
        R"( {"id": 5, "url": "https://b.example/", "title": "B"}]})";
    const std::vector<PageBehind> rows = PagesBehind(history, false, {"https://old.example/"});
    if (require) {
      Check(hung.title.starts_with("a.example isn"), "by its site");
      Check(rows.size() == 2 && rows[0].id == 4 && rows[0].title == "A" && rows[1].id == -1 &&
                rows[1].url == "https://old.example/" && PagesBehind(history, true, {}).empty(),
            "Back's menu, then what it led to before a sleep");
    } else {
      Check(rows.empty(), "no menu without ArgoCore");
    }
  }

  // Argo Proof: a website outside private windows, the engine's call for a page's paragraph, the page's answer and
  // a learned word that stops being suggested.
  if (require) {
    Check(ProofAllows("https://example.com/", false) && !ProofAllows("https://example.com/", true) &&
              !ProofAllows("data:text/html,x", false) && ProofOn() && !ProofAutomatic("https://example.com/"),
          "where Proof works");
    const std::string raw = R"({"id":5,"message":{"type":"lint","text":"Argonauts is an test.","language":"en-US"}})";
    const ProofRequest request = ProofRequestFrom(raw);
    Check(request.kind == "lint" && request.id == 5 &&
              request.detail.rfind("ArgoProofEngine.check(\"Argonauts is an test.\"", 0) == 0,
          "a paragraph becomes the engine's call");
    Check(ProofRequestFrom(R"({"id":5,"message":{"type":"start"}})").kind.empty(), "only lint and learn are taken");
    const std::string engine =
        R"([{"start":0,"end":9,"text":"Argonauts","kind":"spelling","detail":"d","suggestions":["Argonaut"]},)"
        R"({"start":13,"end":15,"text":"an","kind":"grammar","detail":"Incorrect indefinite article.","suggestions":["a"]}])";
    const ProofReply reply = ProofReplyFor(raw, &engine, 0);
    Check(reply.summary == "2 suggestions, first Argonauts \xE2\x86\x92 Argonaut" &&
              reply.script.rfind("argoProofBridge.answer(5, ", 0) == 0,
          "the page gets the engine's suggestions");
    Check(ProofLearn("Argonauts") && ProofReplyFor(raw, &engine, 0).summary == "1 suggestions, first an \xE2\x86\x92 a",
          "a learned word is no longer suggested");
    Check(ProofReplyFor(raw, nullptr, 0).summary == "unavailable" && ProofReplyFor(raw, &engine, 1).summary == "stale",
          "a failed engine and a stale paragraph");
    Check(ProofCommandScript("focusProof") == R"(argoProofBridge.command("focusProof"))" && ProofCommandScript("x").empty(),
          "the commands");
    Check(ProofDeskPage("no-such-folder").empty() && ProofInstructionPage("no-such-folder", "m").empty(),
          "no desk or instruction without their files");
    const std::string asked = ProofDeskMessage(R"({"id":6,"message":{"type":"deskLint","text":"An test.","language":"en"}})");
    Check(ProofRequestFrom(asked).kind == "lint" && ProofReplyFor(asked, nullptr, 0).summary == "unavailable" &&
              ProofDeskMessage(raw).empty(),
          "the desk's check is a page's lint, and only that");
    Check(ProofInstructionToken(R"({"ready":true,"token":"t1"})") == "t1" && ProofInstructionToken("{}").empty() &&
              ProofInstructionScript("t1", "plain") == R"(argoProofBridge.instructed("t1", "plain"))" &&
              ProofInstructionScript("t1", "louder").empty() &&
              ProofInstructionSpeech("ready", "").rfind("argoInstruction.speech(", 0) == 0,
          "an instruction's style for the held selection");
    Check(ToggleProofSite("https://example.com/") && ProofAutomatic("https://example.com/a"), "a site checked by itself");
    ToggleProofSite("https://example.com/");
  } else {
    Check(!ProofAllows("https://example.com/", false) && ProofRequestFrom("{}").kind.empty(), "no Proof without ArgoCore");
  }

  // Argo Speak: the key machine, the capture's place, the words and argo-speak.exe's answers.
  if (require) {
    const SpeakStep wait = SpeakKey("idle", "holdKeyDown");
    Check(wait.state == "waiting" && wait.action == "wait" && SpeakKey("waiting", "waitEnded").action == "start" &&
              SpeakKey("holding", "holdKeyUp").action == "finish" && SpeakKey("waiting", "otherKeyDown").state == "idle" &&
              SpeakKey("toggled", "escape").action == "cancel" && SpeakHoldDelayMs() == 300,
          "Speak's key machine");
    const std::optional<SpeakTarget> target =
        SpeakTargetFrom(R"({"token":"t","x":100,"y":50,"width":300,"height":30})", 1, 1000, 700);
    Check(target && target->token == "t" && target->x == 100 && target->y == 88 && target->width == 440 &&
              !SpeakTargetFrom("null", 1, 1000, 700),
          "the capsule goes below the field");
    const SpeakOutcome heard = SpeakOutcomeOf(R"({"ok":true,"text":" um hello there "})");
    const SpeakOutcome none = SpeakOutcomeOf(R"({"ok":false,"error":"noSpeech"})");
    Check(heard.ok && heard.text == "um hello there" && !none.ok && none.text.find("right Ctrl") != std::string::npos &&
              SpeakTidy(heard.text, false) == "Hello there." && SpeakTidy(heard.text, true) == "um hello there" &&
              SpeakPiece("Hi.", "x") == " Hi." && SpeakPiece("Hi.", "") == "Hi.",
          "what argo-speak.exe heard, tidied");
    const std::vector<SettingRow> rows = SpeakSettingsRows("missing", 0, "");
    Check(rows.size() == 1 && rows[0].key == "speakDownload" && rows[0].kind == "button" &&
              SpeakSettingsRows("ready", 0, "")[0].key == "speakRemove",
          "Settings, Speak");
    Check(SpeakAllows("https://example.com/") && !SpeakAllows("data:text/html,x") &&
              SpeakScript("insert", "t", "hi").find("execCommand('insertText'") != std::string::npos &&
              SpeakScript("eval", "", "").empty() && SpeakPage("m1").find("argoSpeak") != std::string::npos &&
              SpeakShow("listening", "", true, false) == R"(argoSpeak.show(...["listening",""], true, false))",
          "its scripts and page");
  } else {
    Check(!SpeakAllows("https://example.com/") && SpeakScript("capture", "", "").empty() &&
              SpeakSettingsRows("missing", 0, "").empty(),
          "no Speak without ArgoCore");
  }

  // The pop-up blocker: no click, held back; the menu lists each address once; opening takes them off the list.
  {
    Check(PopupBlocked(false, 5, false) && !PopupBlocked(true, 5, false) && !PopupBlocked(false, 5, true) &&
              !PopupBlocked(false, 1, false),
          "a pop-up without a click is held back");
    std::vector<BlockedPopup> list = {{1, "https://a.example/"}, {2, "https://b.example/x"}, {3, "https://a.example/"}};
    const PopupMenu menu = PopupsMenu(list, "https://www.example.com/");
    Check(menu.rows.size() == 2 && menu.rows[0].first == 1 && menu.rows[1].first == 2 &&
              menu.heading == "2 Pop-ups Blocked on This Page" && menu.open_all == "Open All 2 Pop-ups",
          "the menu lists each address once");
    if (require) {
      Check(menu.allow == "Always Allow Pop-ups from example.com" && menu.rows[0].second == "a.example" &&
                menu.button == "Pop-ups Blocked",
            "the menu's words come from ArgoCore");
    }
    const std::vector<std::string> opened = OpenPopups(list, 2);
    Check(opened.size() == 1 && opened[0] == "https://b.example/x" && list.size() == 2, "Open takes one off the list");
    Check(PopupOpened(list, "https://a.example/") && list.empty(), "a clicked link takes its pop-ups off");
    if (require) {
      Check(!PopupsAllowed("https://example.com/") && ChangeSetting("popupsSite", "https://example.com/") &&
                PopupsAllowed("https://example.com/x") && ChangeSetting("popupsSite", "https://example.com/") &&
                !PopupsAllowed("https://example.com/"),
            "Always Allow puts a site in settings.json and takes it out");
    }
    std::vector<BlockedPopup> all = {{4, "https://c.example/"}, {5, "https://d.example/"}};
    const std::vector<std::string> every = OpenPopups(all, std::nullopt);
    Check(every.size() == 2 && every[0] == "https://c.example/" && all.empty() &&
              PopupsMenu(all, "https://example.com/").rows.empty(),
          "Open All opens them in the page's order");
  }

  // Boosts: New Boost makes the site's one in boosts.json, the editor's change reaches its pages, delete takes it off.
  {
    std::filesystem::remove(data / "boosts.json");
    const std::string id = BoostForSite("https://www.example.com/page");
    if (require) {
      Check(id.size() == 36 && std::filesystem::exists(data / "boosts.json"), "New Boost makes the site's boost");
      Check(BoostForSite("https://example.com/") == id, "and opens the same one again");
      Check(BoostForSite("about:blank").empty(), "a page that isn't a website has none");
      Check(!BoostsForPage("https://example.com/"), "an untouched boost changes nothing");
      Check(ChangeBoost(id, "invert", "1") && !ChangeBoost(id, "invert", "1"), "the editor's change is saved once");
      const std::optional<BoostPage> page = BoostsForPage("https://news.example.com/");
      Check(page && page->css.find("invert(1)") != std::string::npos && page->js.empty(), "its pages get it");
      Check(BoostEditorState(id).find("\"invert\":true") != std::string::npos, "the editor reads it");
      Check(ChangeBoost(id, "zapped", "[\"div.ad\"]") && BoostEditorState(id).find("\"zapped\":[\"div.ad\"]") != std::string::npos &&
                BoostsForPage("https://example.com/")->css.find("div.ad { display: none") != std::string::npos,
            "Zap hides part of the page");
      Check(ChangeBoost(id, "unzap", "0") && !ChangeBoost(id, "unzap", "0"), "and Restore brings it back");
      Check(BoostZapScript(ZapStep::kRun).find("__argoZap") != std::string::npos, "Zap has its script");
      const std::vector<BoostRow> rows = BoostList();
      Check(rows.size() == 1 && rows[0].host == "example.com" && rows[0].enabled, "View Boosts lists it");
      Check(ChangeBoost(id, "delete", "1") && BoostList().empty() && !BoostsForPage("https://example.com/"),
            "and Delete takes it off");
    } else {
      Check(id.empty() && BoostList().empty(), "no boosts without ArgoCore");
    }
    std::filesystem::remove(data / "boosts.json");
  }

  // Import Bookmarks…: a Chrome profile's bookmarks become a space of pinned tabs.
  {
    const std::filesystem::path local = data / "import-local";
    std::filesystem::remove_all(local);
    const std::filesystem::path profile = local / "Google" / "Chrome" / "User Data" / "Default";
    std::filesystem::create_directories(profile);
    std::filesystem::create_directories(local / "Google" / "Chrome" / "User Data" / "Crashpad");
    { std::ofstream(profile / "Bookmarks") << "{\"roots\": {\"bookmark_bar\": {\"type\": \"folder\", \"children\": ["
                                              "{\"type\": \"url\", \"name\": \"Zephyr\", \"url\": \"https://zephyr.example/\"}]}}}"; }
    // Its last session: one tab on example.org, an older session file beside it with another.
    auto session = [](const std::string& url) {
      std::string b = "SNSS";
      auto le = [&](uint32_t v) { for (int i = 0; i < 4; ++i) b += static_cast<char>((v >> (8 * i)) & 0xFF); };
      le(3);
      auto command = [&](unsigned char id, const std::string& payload) {
        const size_t size = payload.size() + 1;
        b += static_cast<char>(size & 0xFF);
        b += static_cast<char>(size >> 8);
        b += static_cast<char>(id);
        b += payload;
      };
      auto le_string = [](uint32_t v) { std::string out; for (int i = 0; i < 4; ++i) out += static_cast<char>((v >> (8 * i)) & 0xFF); return out; };
      command(0, le_string(1) + le_string(7));  // SetTabWindow {window 1, tab 7}
      std::string fields = le_string(7) + le_string(0) + le_string(static_cast<uint32_t>(url.size())) + url;
      while (fields.size() % 4) fields += '\0';
      fields += le_string(0);  // no title
      command(6, le_string(static_cast<uint32_t>(fields.size())) + fields);
      return b;
    };
    std::filesystem::create_directories(profile / "Sessions");
    { std::ofstream(profile / "Sessions" / "Session_100", std::ios::binary) << session("https://older.example/"); }
    std::filesystem::last_write_time(profile / "Sessions" / "Session_100",
                                     std::filesystem::file_time_type::clock::now() - std::chrono::hours(1));
    { std::ofstream(profile / "Sessions" / "Session_200", std::ios::binary) << session("https://example.org/"); }
    Check(LastSession(profile) == profile / "Sessions" / "Session_200", "the newest session file is the last session");
    const std::vector<ImportSource> sources = BookmarkSources(local, local);
    if (require) {
      Check(sources.size() == 1 && sources[0].name == "Chrome" && sources[0].profiles.size() == 1 &&
                sources[0].profiles[0].space == "Chrome",
            "Chrome's one profile is found");
      const size_t before = LoadSpaces().size();
      std::vector<std::string> added;
      int open_tabs = -1;
      Check(!sources.empty() && ImportBookmarks(sources[0], &added, &open_tabs) == 1 && added.size() == 1,
            "its bookmark comes over");
      Check(open_tabs == 1, "and its last session's open tab");
      const std::vector<SpaceInfo> spaces = LoadSpaces();
      Check(spaces.size() == before + 1 && spaces.back().title == "Chrome" && spaces.back().id == added[0],
            "as a new space named Chrome");
      const std::vector<SavedTab> tabs = added.empty() ? std::vector<SavedTab>() : LoadSidebarTabs(added[0]);
      Check(tabs.size() == 2 && tabs[0].section == "pinned" && tabs[0].url == "https://zephyr.example/" &&
                tabs[0].name == "Zephyr",
            "its bookmark a pinned tab named as it was");
      Check(tabs.size() == 2 && tabs[1].section == "today" && tabs[1].url == "https://example.org/",
            "its open tab in Today");
      if (!added.empty()) Check(DeleteSpace(added[0]), "and the space can go again");
    } else {
      Check(sources.empty(), "nothing to import without ArgoCore");
    }
    std::filesystem::remove_all(local);
  }

  // Firefox: its default profile's bookmarks and open tabs, then the sites visited most in it. Its files stay as they are.
  {
    const std::filesystem::path local = data / "firefox-import";
    std::filesystem::create_directories(local / "Mozilla");
    std::filesystem::copy(std::filesystem::path(ARGO_SOURCE_DIR) / "tests" / "fixtures" / "firefox", local / "Mozilla" / "Firefox",
                          std::filesystem::copy_options::recursive);
    const std::vector<ImportSource> sources = BookmarkSources(local, local);
    if (require) {
      Check(sources.size() == 1 && sources[0].name == "Firefox" && sources[0].kind == ImportSource::Kind::kFirefox && sources[0].profiles.size() == 1 &&
                sources[0].profiles[0].folder.filename() == "check.default-release",
            "Firefox's default profile is found");
      std::vector<std::string> added;
      int open_tabs = -1;
      Check(!sources.empty() && ImportBookmarks(sources[0], &added, &open_tabs) == 4 && open_tabs == 1 && added.size() == 1,
            "Firefox's bookmarks and open tab come over");
      const std::vector<SavedTab> tabs = added.empty() ? std::vector<SavedTab>() : LoadSidebarTabs(added[0]);
      const auto has = [&](const char* section, const char* url, const char* name) {
        return std::any_of(tabs.begin(), tabs.end(), [&](const SavedTab& tab) {
          return tab.section == section && tab.url == url && (tab.name.empty() ? tab.title : tab.name) == name;
        });
      };
      Check(has("pinned", "https://example.org/", "Example Domain") && has("pinned", "https://zephyr.example/news/today", "Zephyr news") &&
                has("pinned", "https://github.com/pulls", "Pulls") && has("today", "https://example.net/", "Example"),
            "pinned, in the menu's folder and in Today");
      const std::vector<WelcomeSite> sites = sources.empty() ? std::vector<WelcomeSite>() : WelcomeSites(sources[0]);
      Check(sites.size() == 12 && sites[0].name == "Zephyr" && sites[0].url == "https://zephyr.example/" && sites[0].visited &&
                sites[1].name == "GitHub" && sites[1].visited && sites[2].visited && !sites[3].visited && sites[3].name == "Gmail",
            "the sites visited most come first, without the search engine");
      if (!added.empty()) {
        Check(AddWelcomeFavorites(added[0], "0,3", sites), "picked ones are added");
        size_t favorites = 0;
        for (const SavedTab& tab : LoadSidebarTabs(added[0])) {
          favorites += tab.section == "favorite" && (tab.url == "https://zephyr.example/" || tab.url == "https://mail.google.com/");
        }
        Check(favorites == 2, "to the favorites");
        Check(DeleteSpace(added[0]), "and the space can go again");
      }
      Check(QueryCopy(local / "Mozilla" / "Firefox" / "profiles.ini", "SELECT 1 FROM moz_places").empty(), "a file that isn't a database");
    } else {
      Check(sources.empty(), "nothing to import without ArgoCore");
    }
    std::filesystem::remove_all(local);
  }

  // Zen: its spaces, whichever file they are in. A damaged newest file leaves its backup.
  {
    const std::filesystem::path local = data / "zen-import";
    const std::filesystem::path profile = local / "zen" / "Profiles" / "check";
    std::filesystem::create_directories(profile / "zen-sessions-backup");
    std::filesystem::copy_file(std::filesystem::path(ARGO_SOURCE_DIR) / "tests" / "fixtures" / "firefox" / "Profiles" /
                                   "check.default-release" / "places.sqlite",
                               profile / "places.sqlite");
    { std::ofstream(local / "zen" / "profiles.ini") << "[Profile0]\nPath=Profiles/check\nIsRelative=1\n"; }
    { std::ofstream(profile / "zen-sessions.jsonlz4", std::ios::binary) << "mozLz4"; }
    {
      const std::string json = "{\"spaces\":[{\"uuid\":\"a\",\"name\":\"Garden\"}],\"tabs\":[{\"zenWorkspace\":\"a\","
                               "\"entries\":[{\"url\":\"https://moss.example/\",\"title\":\"Moss\"}]}]}";
      std::string packed("mozLz40\0", 8);
      for (int i = 0; i < 4; ++i) packed += static_cast<char>((json.size() >> (8 * i)) & 0xFF);
      packed += static_cast<char>(0xF0);
      packed += static_cast<char>(json.size() - 15);  // one run of literals, under 270 long
      std::ofstream(profile / "zen-sessions-backup" / "clean.jsonlz4", std::ios::binary) << packed + json;
      Check(json.size() < 270, "the made-up session fits one run");
    }
    const std::vector<ImportSource> sources = BookmarkSources(local, local);
    if (require) {
      Check(sources.size() == 1 && sources[0].name == "Zen" && sources[0].has_spaces(), "Zen is found");
      std::vector<std::string> added;
      int open_tabs = -1;
      const int count = sources.empty() ? -1 : ImportBookmarks(sources[0], &added, &open_tabs);
      Check(count == 4 && open_tabs == 1 && added.size() == 1 && LoadSpaces().back().title == "Garden",
            "its space comes over, with the bookmarks in it");
      for (const std::string& space : added) DeleteSpace(space);
    } else {
      Check(sources.empty(), "no Zen without ArgoCore");
    }
    std::filesystem::remove_all(local);
  }

  // Arc, in the folder Windows gives an installed app: its two spaces come over in order, with their names and tabs.
  {
    const std::filesystem::path local = data / "arc-import";
    const std::filesystem::path arc = local / "Packages" / "TheBrowserCompany.Arc_check" / "LocalCache" / "Local" / "Arc";
    std::filesystem::create_directories(arc);
    std::filesystem::create_directories(local / "Packages" / "TheBrowserCompany.ArcBeta_check");
    std::filesystem::copy_file(std::filesystem::path(ARGO_SOURCE_DIR) / "tests" / "fixtures" / "arc" / "StorableSidebar.json",
                               arc / "StorableSidebar.json");
    std::filesystem::copy_file(std::filesystem::path(ARGO_SOURCE_DIR) / "tests" / "fixtures" / "arc" / "StorableArchiveItems.json",
                               arc / "StorableArchiveItems.json");
    std::filesystem::copy_file(std::filesystem::path(ARGO_SOURCE_DIR) / "tests" / "fixtures" / "arc" / "StorableLinkRouting.json",
                               arc / "StorableLinkRouting.json");
    std::filesystem::create_directories(arc / "User Data" / "Profile 2");
    std::filesystem::copy_file(std::filesystem::path(ARGO_SOURCE_DIR) / "tests" / "fixtures" / "arc" / "Favicons",
                               arc / "User Data" / "Profile 2" / "Favicons");
    std::ofstream(arc / "User Data" / "Local State") << R"({"profile":{"info_cache":{"Profile 2":{"name":"Office"}}}})";
    const std::vector<ImportSource> sources = BookmarkSources(local, local);
    if (require) {
      std::filesystem::copy_file(data / "sidebar.json", local / "sidebar.json");
      const auto old = [] {
        const std::vector<HistoryRow> archived = ArchivedTabs(1000);
        return std::count_if(archived.begin(), archived.end(),
                             [](const HistoryRow& row) { return row.url.rfind("https://example.com/old/", 0) == 0; });
      };
      Check(old() == 0, "nothing of Arc's in the archive yet");
      Check(sources.size() == 1 && sources[0].name == "Arc" && sources[0].kind == ImportSource::Kind::kArc, "Arc is found");
      std::vector<std::string> added;
      int open_tabs = -1;
      const int count = sources.empty() ? -1 : ImportBookmarks(sources[0], &added, &open_tabs);
      Check(count == 6 && open_tabs == 5 && added.size() == 2, "its favorites, pinned tabs and open tabs come over");
      const std::vector<SpaceInfo> spaces = LoadSpaces();
      Check(spaces.size() > 2 && spaces[spaces.size() - 2].title == "Home" && spaces.back().title == "Work" && added.size() == 2 &&
                added[0] == spaces[spaces.size() - 2].id && added[1] == spaces.back().id,
            "as its two spaces");
      Check(sources.empty() || WelcomeSites(sources[0]).empty(), "with no other favorites offered");
      Check(old() == 2, "and its archived tabs");
      const std::vector<ProfileInfo> profiles = LoadProfiles();
      Check(std::count_if(profiles.begin(), profiles.end(), [](const ProfileInfo& profile) { return profile.name == "Office"; }) == 1,
            "a space on a profile of its own gets one of its name");
      const std::filesystem::path icon = data / "Favicons" / SiteIconFile("https://example.com/mail");
      std::ifstream in(icon, std::ios::binary);
      const std::string png((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
      Check(png.size() > 24 && png.compare(1, 3, "PNG") == 0 && png[19] == 32, "its sites' icons come over, the one sharp in the sidebar");
      in.close();
      const LinkDestination work = LinkDestinationFor("https://work.example.com/x"), standup = LinkDestinationFor("https://example.com/standup");
      Check(added.size() == 2 && work.kind == LinkDestination::kLittleWindow && work.space == added[1] &&
                standup.kind == LinkDestination::kSpace && standup.space == added[0], "and its routes point at the new spaces");
      if (!sources.empty()) ImportBookmarks(sources[0], &added);
      Check(old() == 2 && added.size() == 4, "once, when it's imported again");
      for (const std::string& space : added) DeleteSpace(space);
      // Its profile goes too, for what is tested after.
      std::filesystem::copy_file(local / "sidebar.json", data / "sidebar.json", std::filesystem::copy_options::overwrite_existing);
    } else {
      Check(sources.empty(), "no Arc without ArgoCore");
    }
    std::filesystem::remove_all(local);
  }

  // A first launch: the first space keeps its id once sidebar.json is written, so
  // the editor can change it.
  if (require) {
    const std::filesystem::path sidebar = data / "sidebar.json";
    const std::filesystem::path aside = data / "sidebar.json.aside";
    std::error_code error;
    std::filesystem::rename(sidebar, aside, error);
    Check(!std::filesystem::exists(sidebar), "no sidebar.json yet");
    Check(EnsureSidebar() && std::filesystem::exists(sidebar), "a fresh one is written");
    const std::string first = LoadSpaces().front().id;
    Check(RenameSpace(first, "Home") && LoadSpaces().front().id == first && LoadSpaces().front().title == "Home",
          "and its first space can be renamed");
    std::filesystem::remove(sidebar, error);
    std::filesystem::rename(aside, sidebar, error);
  }

  // Spaces: a new one, its own Today tabs, a tab moved to it, and the bar's rows for it.
  {
    const std::vector<SpaceInfo> before = LoadSpaces();
    const std::string added = AddSpace();
    const std::vector<SpaceInfo> spaces = LoadSpaces();
    if (require) {
      Check(spaces.size() == before.size() + 1 && spaces.back().id == added, "a new space comes last");
      Check(spaces.back().title == "Space 2", "named by its place: " + spaces.back().title);
      Check(AddTodayTab(added, "https://moved.example/", "Moved"), "a tab moves to it");
      const std::vector<SavedTab> moved = LoadTodayTabs(added);
      Check(moved.size() == 1 && moved[0].url == "https://moved.example/", "it holds the moved tab");
      std::vector<SavedTab> first = LoadTodayTabs();
      Check(first.empty() || first[0].url != "https://moved.example/", "the first space doesn't");
      std::vector<SavedTab> work = {{"", "https://work.example/", "Work"}};
      Check(SaveTodayTabs(work, added), "a space's tabs are saved");
      Check(LoadTodayTabs(added).size() == 1 && LoadTodayTabs(added)[0].url == "https://work.example/",
            "and come back for that space");
      const std::vector<BarTab> one = {{"https://p.example/", "Page", 0}};
      const BarResult space = CommandBarRows("space 2", one, 0, spaces, spaces.front().id);
      bool switches = false;
      for (const BarRow& row : space.rows) switches |= row.kind == "space" && row.url == added;
      Check(switches, "Switch to Space 2 is offered");
      const BarResult dupl = CommandBarRows("dupl", one, 0, spaces, spaces.front().id);
      Check(!dupl.rows.empty() && dupl.rows[0].kind == "command" && dupl.rows[0].url == "duplicateTab",
            "a command the text names leads");
      // Its tabs in their three places: pinned and a favorite join the Today tab.
      std::vector<SavedTab> all = {{"", "https://fav.example/", "Fav", "favorite"},
                                   {"", "https://pin.example/", "Pin", "pinned"},
                                   {LoadTodayTabs(added)[0].id, "https://work.example/", "Work", "today"}};
      Check(SaveSidebarTabs(all, added), "favorites, pinned and Today tabs are saved");
      const std::vector<SavedTab> back = LoadSidebarTabs(added);
      Check(back.size() == 3 && back[0].section == "favorite" && back[1].section == "pinned" &&
                back[2].section == "today" && back[2].id == all[2].id && !all[0].id.empty(),
            "and come back in their places, with their ids");
      all[2].section = "pinned";
      Check(SaveSidebarTabs(all, added) && LoadSidebarTabs(added)[2].section == "pinned" &&
                LoadTodayTabs(added).empty(),
            "a pinned Today tab leaves Today");
      // A folder among the pinned tabs, holding one.
      const std::string folder_id = "0F000000-0000-0000-0000-0000000000F1";
      SavedTab folder{folder_id, "", "Work", "pinned", true, ""};
      all.insert(all.begin() + 2, folder);
      all[3].parent = folder_id;
      Check(SaveSidebarTabs(all, added), "a folder is saved");
      const std::vector<SavedTab> foldered = LoadSidebarTabs(added);
      Check(foldered.size() == 4 && foldered[2].folder && foldered[2].title == "Work" &&
                foldered[2].id == folder_id && foldered[3].parent == folder_id && foldered[3].id == all[3].id,
            "and comes back before the tab it holds");
      // The archive clock: a Today tab last shown long ago is due, unless it's shown.
      all.push_back({"", "https://old.example/", "Old", "today"});
      all.back().last_active = 1000;  // 1970
      Check(SaveSidebarTabs(all, added) && LoadSidebarTabs(added).back().last_active == 1000,
            "when a tab was last shown is kept");
      // Rename Tab…: the tab's own name is kept beside the page's title, trimmed, until cleared.
      all.back().name = " Old one ";
      Check(SaveSidebarTabs(all, added) && LoadSidebarTabs(added).back().name == "Old one" &&
                LoadSidebarTabs(added).back().title == "Old",
            "a tab's own name is kept");
      all.back().name.clear();
      Check(SaveSidebarTabs(all, added) && LoadSidebarTabs(added).back().name.empty(), "and cleared");
      // Mute / Unmute Tab: kept with the tab.
      all.back().muted = true;
      Check(SaveSidebarTabs(all, added) && LoadSidebarTabs(added).back().muted && !LoadSidebarTabs(added)[0].muted,
            "a muted tab is kept muted");
      all.back().muted = false;
      Check(SaveSidebarTabs(all, added) && !LoadSidebarTabs(added).back().muted, "and unmuted");
      // Live folders: GitHub's, added, permitted its own site only, refreshed and gone again.
      const std::filesystem::path plugins = std::filesystem::path(ARGO_SOURCE_DIR) / "resources" / "live-folder-plugins";
      Check(LiveServices(plugins).find("argo.github") != std::string::npos, "the live folders' services are listed");
      Check(LiveAddScript(plugins, "argo.gitlab", "", "m:").find("describe()") != std::string::npos, "a new one asks its plugin");
      std::string why;
      Check(AddLiveFolder(added, plugins, "argo.gitlab", "{}", &why).empty() && !why.empty(), "no answer, no folder");
      const std::string live = AddLiveFolder(added, plugins, "argo.github",
          R"({"describe":{"folderTitle":"Pull Requests","menuTitle":"Pull Requests","icon":"icon.svg","filters":[{"id":"authored","title":"Mine","enabledByDefault":true}],"statusMessages":{}},"address":"","signIn":null})",
          &why);
      const std::vector<LiveFolderInfo> lives = LoadLiveFolders(added);
      auto line = [&](const std::string& title) {
        for (const SavedTab& tab : LoadSidebarTabs(added)) if (tab.title == title) return tab;
        return SavedTab();
      };
      Check(lives.size() == 1 && lives[0].id == live && lives[0].due && line("Pull Requests").live, "a live folder is added, due a refresh");
      const LiveRun run = LiveRefresh(live, plugins, "m:");
      Check(run.script.find("github.com/pulls") != std::string::npos && !run.context.empty(), "its refresh has a script");
      std::string to;
      std::vector<std::string> headers;
      Check(LivePermits(live, R"({"url":"https://github.com/pulls","headers":{"Accept":"text/html"}})", to, headers) &&
                to == "https://github.com/pulls" && headers == std::vector<std::string>{"Accept: text/html"}, "it may read GitHub");
      to = "https://example.com/";
      Check(!LivePermits(live, R"({"url":"https://github.com/pulls"})", to, headers), "but no other site it is sent to");
      Check(ApplyLiveRefresh(live, run.context, R"({"snapshot":{"items":[{"id":"1","url":"https://github.com/a/b/pull/1","title":"One"}],"actions":[],"preservedGroups":[]}})") &&
                line("One").parent == live && !LoadLiveFolders(added)[0].due,
            "a refresh fills it");
      Check(!ApplyLiveRefresh(live, "other", "{}") && !ExpireLiveTabs(added, {}), "an old answer and a kept tab change nothing");
      Check(LiveFolderState(live).find("Pull Requests") != std::string::npos, "its page has its name");
      Check(ChangeLiveFolder(live, "delete", "") && LoadLiveFolders(added).empty(), "and it is deleted with its tabs");
      // Edit Theme Color…: the space's colour, saved.
      Check(ChangeSpaceTheme(added, "preset", "0x5") && SpaceThemeState(added).find("\"color\":\"#F8D558\"") != std::string::npos,
            "a space takes a colour from the theme editor");
      Check(!ChangeSpaceTheme(added, "preset", "9x9") || SpaceThemeState(added).find("#F8D558") != std::string::npos,
            "and only one it offers");
      // Its dark side: chosen, or on Auto while Windows' apps are dark.
      const auto look = [&added]() {
        for (const SpaceInfo& space : LoadSpaces()) {
          if (space.id == added) return space;
        }
        return SpaceInfo{};
      };
      Check(!look().dark && look().ink.empty(), "a space on Auto is light while Windows is");
      SetSystemDark(true);
      Check(look().dark && look().ink.size() == 7 && BlankWindowLook().dark, "and dark while Windows is");
      Check(ChangeSpaceTheme(added, "appearance", "light") && !look().dark, "Light stays light");
      SetSystemDark(false);
      Check(ChangeSpaceTheme(added, "appearance", "dark") && look().dark && !BlankWindowLook().dark, "and Dark dark");
      Check(ChangeSpaceTheme(added, "appearance", "auto") && !look().dark, "until it's on Auto again");
      // Change Icon…: the key of its picture is kept with the tab, until the site's icon is back.
      const TabIconPick pick = PickTabIcon(" \xF0\x9F\x94\xA5 ", true);
      Check(pick.emoji == "\xF0\x9F\x94\xA5" && TabIconFile(pick.key) == pick.key + ".png", "an emoji typed is picked");
      Check(PickTabIcon("", true).emoji.empty() && !PickTabIcon("", true).key.empty(), "else the picture");
      Check(PickTabIcon(" ", false).key.empty() && TabIconFile("../settings").empty(), "or the site's icon");
      all.back().icon = pick.key;
      Check(SaveSidebarTabs(all, added) && LoadSidebarTabs(added).back().icon == pick.key &&
                LoadSidebarTabs(added)[0].icon.empty(),
            "a tab's own icon is kept");
      all.back().icon.clear();
      Check(SaveSidebarTabs(all, added) && LoadSidebarTabs(added).back().icon.empty(), "and taken away");
      std::vector<DueTab> due = AutoArchiveDue({});
      Check(due.size() == 1 && due[0].id == all.back().id && due[0].space == added, "a tab left unused is due");
      Check(AutoArchiveDue({all.back().id}).empty(), "the shown tab isn't");
      Check(RemoveFromSidebar({all.back().id}) && AutoArchiveDue({}).empty() && LoadSidebarTabs(added).size() == 4,
            "and it can leave sidebar.json");
      // Split View: a Today split before its panes, kept as the Mac keeps it.
      {
        std::vector<SavedTab> rest = LoadSidebarTabs(added);
        std::vector<SavedTab> split_tabs = rest;
        SavedTab split;
        split.id = "5B000000-0000-0000-0000-000000000001";
        split.split = true;
        split.vertical = true;
        split.focus = 1;
        split_tabs.push_back(split);
        split_tabs.push_back({"", "https://left.example/", "Left", "today", false, split.id});
        split_tabs.push_back({"", "https://right.example/", "Right", "today", false, split.id});
        Check(SaveSidebarTabs(split_tabs, added), "a split is saved");
        const std::vector<SavedTab> with_split = LoadSidebarTabs(added);
        Check(with_split.size() == 7 && with_split[4].split && with_split[4].id == split.id && with_split[4].vertical &&
                  with_split[4].focus == 1 && with_split[5].parent == split.id && with_split[6].parent == split.id &&
                  with_split[6].url == "https://right.example/" && !split_tabs[6].id.empty(),
              "and comes back before its panes, which name it");
        Check(with_split[4].widths == std::vector<double>({-1, -1}), "with no widths of its own");
        std::vector<SavedTab> expanded = with_split;
        expanded[4].widths = {0, 1};  // Expand Current Split on the second pane
        Check(SaveSidebarTabs(expanded, added) && LoadSidebarTabs(added)[4].widths == std::vector<double>({0, 1}),
              "Expand Current Split is kept as the Mac's width factors");
        expanded[4].widths = {0.25, -1};
        Check(SaveSidebarTabs(expanded, added) && LoadSidebarTabs(added)[4].widths == std::vector<double>({0.25, -1}),
              "a pane without one stays without one");
        expanded[4].widths.clear();
        Check(SaveSidebarTabs(expanded, added) && LoadSidebarTabs(added)[4].widths == std::vector<double>({-1, -1}),
              "and equal shares again keep none");
        Check(SaveSidebarTabs(rest, added) && LoadSidebarTabs(added).size() == 4, "a split closed takes its panes");
      }
      // Tidy Tabs' groups: one of Today's folders before its tabs, which name it, as the Mac keeps tab groups.
      {
        std::vector<SavedTab> rest = LoadSidebarTabs(added);
        std::vector<SavedTab> grouped = rest;
        const std::string group_id = "6C000000-0000-0000-0000-000000000001";
        grouped.push_back({"", "https://loose.example/", "Loose", "today"});
        grouped.push_back({group_id, "", "Birds", "today", true, ""});
        grouped.push_back({"", "https://owl.example/", "Owl", "today", false, group_id});
        grouped.push_back({"", "https://heron.example/", "Heron", "today", false, group_id});
        Check(SaveSidebarTabs(grouped, added), "a Today group is saved");
        const std::vector<SavedTab> back_grouped = LoadSidebarTabs(added);
        Check(back_grouped.size() == 8 && back_grouped[5].folder && back_grouped[5].section == "today" &&
                  back_grouped[5].id == group_id && back_grouped[5].title == "Birds" &&
                  back_grouped[6].parent == group_id && back_grouped[7].parent == group_id &&
                  back_grouped[4].parent.empty() && !grouped[7].id.empty(),
              "and comes back before its tabs, which name it");
        grouped.erase(grouped.begin() + 5, grouped.end());
        Check(SaveSidebarTabs(grouped, added) && LoadSidebarTabs(added).size() == 5, "a group gone takes its tabs");
        Check(SaveSidebarTabs(rest, added) && LoadSidebarTabs(added).size() == 4, "and the loose tab goes too");
      }
      Check(AutoArchiveNotice(2) == "Auto archived 2 tabs" && AutoArchiveNotice(0).empty(), "the notice says how many");
      // The editor names it; Delete Space hands its tabs to the archive and removes it.
      Check(RenameSpace(added, "Work"), "the editor saves a name");
      Check(LoadSpaces().back().title == "Work", "the space has its name");
      // Manage Spaces moves it first and back last.
      Check(MoveSpace(added, 0) && LoadSpaces().front().id == added, "Manage Spaces puts a space first");
      Check(MoveSpace(added, 99) && LoadSpaces().back().id == added, "and last again, the place clamped");
      Check(SpaceSwatches().size() == 9 && SpaceSwatches()[0].size() == 7, "the editor has nine colours");
      Check(StyleSpace(added, "\xF0\x9F\x8D\x8B", 3) && LoadSpaces().back().emoji == "\xF0\x9F\x8D\x8B" &&
                LoadSpaces().back().swatch == 3 && LoadSpaces().back().sidebar.size() == 7 &&
                LoadSpaces().back().shown[0] == '#',
            "and an icon and a colour, with the sidebar's colours");
      // A space's own search engine: saved, then the bar searches with it while the space is shown.
      Check(SetSpaceEngine(added, "kagi") && LoadSpaces().back().engine == "kagi",
            "a space keeps its own search engine");
      UseSpaceEngine(LoadSpaces().back().engine);
      Check(NavigationForTyped("argo ship").find("kagi.com") != std::string::npos &&
                SearchEngineName() == "kagi",
            "and words typed in it search with that engine");
      UseSpaceEngine(LoadSpaces().front().engine);
      Check(NavigationForTyped("argo ship").find("kagi.com") == std::string::npos,
            "another space searches with the settings' engine");
      Check(SetSpaceEngine(added, "") && LoadSpaces().back().engine.empty(), "and the default comes back");
      // A symbol, then a picture, as the space's icon.
      const auto symbols = SpaceSymbols();
      Check(symbols.size() == 24 && symbols[0].first == "star.fill" && symbols[0].second == "\xE2\xAD\x90",
            "the editor offers symbols as emoji (star.fill is a star), never the icon font");
      Check(SetSpaceSymbol(added, "star.fill") && LoadSpaces().back().symbol == "star.fill" &&
                LoadSpaces().back().glyph == "\xE2\xAD\x90" && LoadSpaces().back().emoji.empty(),
            "a symbol takes the emoji's place");
      const std::string png =
          "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mNk+M9QDwADhgGAWjR9awAAAABJRU5ErkJggg==";
      Check(SetSpacePicture(added, png) && LoadSpaces().back().picture && SpacePicture(added) == png &&
                LoadSpaces().back().symbol.empty(),
            "and a picture the symbol's");
      Check(SetSpacePicture(added, "R0lGODlh") && SpacePicture(added) == png, "only a PNG is taken");
      // A space's profile: a new one by name, then Default again; the profile stays listed.
      Check(LoadProfiles().size() == 1 && LoadProfiles()[0].name == "Default" && LoadProfiles()[0].folder.empty(),
            "Default is the only profile at first");
      Check(SetSpaceProfile(added, "", "Work") && LoadProfiles().size() == 2 &&
                LoadSpaces().back().profile == LoadProfiles()[1].folder &&
                LoadProfiles()[1].folder == "Profile " + LoadProfiles()[1].id,
            "a space gets a new profile, in its own folder");
      Check(SetSpaceProfile(added, "", "") && LoadSpaces().back().profile.empty() && LoadProfiles().size() == 2,
            "and goes back to Default");
      const std::vector<SavedTab> held = SpaceTabs(added);
      Check(held.size() == 3, "its tabs are listed for the archive");
      Check(DeleteSpace(added), "a space goes");
      Check(LoadSpaces().size() == before.size(), "and is gone");
      Check(before.size() != 1 || !DeleteSpace(LoadSpaces().front().id), "the last space stays");
    } else {
      Check(spaces.empty() && added.empty(), "no spaces without ArgoCore");
      Check(!RenameSpace("x", "Work") && !DeleteSpace("x") && !MoveSpace("x", 0), "no editing without ArgoCore");
    }
  }

  // Privacy switches: settings.json's (DuckDuckGo's file leaves them at the Mac's defaults).
  Check(HttpsOnly(), "secure connections are on by default");
  Check(!BlockCookieBanners(), "cookie banners are left by default");
  Check(CookieBannerScript().empty(), "no banner script when the switch is off");

  // Blocking: Argo's lists, third-party only, nothing without ArgoCore.
  {
    const std::string status = LoadBlocker(std::filesystem::path(ARGO_SOURCE_DIR) / "core" / "resources" / "blocklist");
    std::printf("%s\n", status.c_str());
    const Verdict ad = BlockVerdict("https://doubleclick.net/ad.js", "https://news.example/", "script");
    const Verdict own = BlockVerdict("https://ad.doubleclick.net/x.js", "https://www.doubleclick.net/", "script");
    const Verdict page = BlockVerdict("https://doubleclick.net/", "https://news.example/", "main_frame");
    const Verdict plain = BlockVerdict("https://example.com/app.js", "https://news.example/", "script");
    Check(ad == (require ? Verdict::kDomain : Verdict::kAllow), "a listed domain on another site");
    Check(own == Verdict::kAllow, "first-party requests go");
    Check(page == Verdict::kAllow, "a page's own document goes");
    Check(plain == Verdict::kAllow, "unlisted requests go");
  }

  // Downloaded lists: EasyList and the others are due on a new profile, a fetched
  // list is kept in Blocklists, and the blocker loaded again stops what it lists.
  {
    const std::vector<std::string> due = BlockListsDue(ListsDue::kLaunch);
    Check(due.size() == (require ? 5u : 0u), "the standard lists are due without copies");
    Check(!require || due.front() == "https://easylist.to/easylist/easylist.txt", "EasyList first");
    const std::string list = "[Adblock Plus 2.0]\n! Title: Argo test list\n/banner-ads/*$image\n##.ad_banner\n";
    const std::string kept = StoreBlockList("https://easylist.to/easylist/easylist.txt", list);
    std::printf("%s\n", kept.c_str());
    Check(!require || kept.rfind("kept", 0) == 0, "a fetched list is kept");
    Check(BlockListsDue(ListsDue::kLaunch).size() == (require ? 4u : 0u), "a kept list isn't due again");
    const std::string banner = "https://cdn.example/banner-ads/1.png";
    Check(BlockVerdict(banner, "https://news.example/", "image") == Verdict::kAllow, "not before it's loaded");
    std::printf("%s\n", ReloadBlockerWithLists().c_str());
    Check(BlockVerdict(banner, "https://news.example/", "image") == (require ? Verdict::kFilter : Verdict::kAllow),
          "the downloaded list's rule stops it");
    Check(BlockVerdict("https://doubleclick.net/ad.js", "https://news.example/", "script") ==
              (require ? Verdict::kDomain : Verdict::kAllow), "Argo's own lists still apply");
    // The list's hiding rule reaches the page itself, and only web pages.
    const std::string hiding = PageFilterScript("https://news.example/");
    Check(require ? hiding.find(".ad_banner{display:none!important}") != std::string::npos : hiding.empty(),
          "the downloaded list hides its ads on a page");
    Check(PageFilterScript("about:blank").empty(), "nothing for a page that isn't on the web");
  }

  // Downloads in downloads.json, as the Mac keeps them, and the tray's rows.
  {
    const std::filesystem::path file = data / "downloaded.txt";
    { std::ofstream(file) << "hello"; }
    Check(AddDownload(file.string(), "") == require, "a finished download is kept only with ArgoCore");
    const std::vector<FinishedDownload> tray = DownloadTray(5);
    Check(require ? tray.size() == 1 && tray[0].path == file.string() && !tray[0].subtitle.empty() : tray.empty(),
          "the tray lists it");
    if (require) {
      // Tidy Downloads renamed it: the tray follows the file.
      const std::filesystem::path tidied = data / "Downloaded file.txt";
      std::filesystem::rename(file, tidied);
      const bool moved = MoveDownload(file.string(), tidied.string());
      const std::vector<FinishedDownload> after = DownloadTray(5);
      Check(moved && after.size() == 1 && after[0].path == tidied.string(), "a renamed download moves with it");
      Check(!MoveDownload(file.string(), tidied.string()), "and an address no entry has moves nothing");
      std::filesystem::rename(tidied, file);
      Check(MoveDownload(tidied.string(), file.string()), "and back");
      Check(HideDownload(tray[0].id) && DownloadTray(5).empty() && std::filesystem::exists(file),
            "hiding it keeps the file");
    } else {
      Check(!MoveDownload(file.string(), "x"), "nothing moves without ArgoCore");
    }
    Check(DownloadSubtitle(DownloadState::kRunning, 1200000, 3000000, 400000) == "1.2 MB of 3 MB \xE2\x80\x94 400 KB/s",
          "a running download says how far it is, with or without ArgoCore");
    Check(DownloadSubtitle(DownloadState::kFailed, 0, 0, 0) == "Failed to Download", "and a failed one");
  }

  // Shared favorites: two spaces on one profile show one list, and each its own again when turned off.
  {
    Check(!SharedFavoritesOn(), "favorites aren't shared by default");
    if (require) {
      if (LoadSpaces().size() < 2) AddSpace();
      const std::vector<SpaceInfo> spaces = LoadSpaces();
      Check(spaces.size() >= 2, "two spaces to share between");
      if (spaces.size() >= 2) {
        std::vector<SavedTab> first = LoadSidebarTabs(spaces[0].id);
        first.push_back({"", "https://shared-one.test/", "One", "favorite"});
        SaveSidebarTabs(first, spaces[0].id);
        std::vector<SavedTab> second = LoadSidebarTabs(spaces[1].id);
        second.push_back({"", "https://shared-two.test/", "Two", "favorite"});
        SaveSidebarTabs(second, spaces[1].id);
        auto favorites = [](const std::string& space) {
          std::vector<std::string> urls;
          for (const SavedTab& t : LoadSidebarTabs(space)) {
            if (t.section == "favorite" && !t.folder) urls.push_back(t.url);
          }
          return urls;
        };
        Check(SetSharedFavorites(true) && SharedFavoritesOn(), "sharing turns on");
        Check(favorites(spaces[0].id) == favorites(spaces[1].id) && favorites(spaces[0].id).size() >= 2,
              "both spaces show one list");
        Check(ShapeFavorites() && favorites(spaces[0].id) == favorites(spaces[1].id), "shaping again changes nothing");
        Check(SetSharedFavorites(false) && !SharedFavoritesOn(), "and off");
        Check(favorites(spaces[0].id) == favorites(spaces[1].id), "each space keeps the list as its own");
      }
    } else {
      Check(!SetSharedFavorites(true) && !ShapeFavorites(), "nothing to share without ArgoCore");
    }
  }

  // Settings sync: this PC's bundle to the folder, another PC's back.
  if (ArgoCoreLoaded()) {
    LoadSync("This PC", "one");
    Check(SyncFolder().empty() && SyncAct("poll", "", {}).does.empty(), "sync is off at first");
    const SyncAnswer first = SyncAct("enable", "C:\\OneDrive\\Argo", {});
    Check(first.does == "write" && first.bundle.size() == 4 && first.bundle.back().first == "manifest.json",
          "turned on, the bundle goes to an empty folder, its manifest last");
    Check(SyncFolder() == "C:\\OneDrive\\Argo" && std::filesystem::exists(data / "sync.json"), "and the folder is kept");
    SyncWritten("");
    std::vector<SyncFile> folder;
    for (const auto& [name, text] : first.bundle) folder.push_back({name, text, false});
    Check(SyncAct("poll", "", folder).does.empty(), "nothing changed: nothing written");
    const std::string shape = SyncShape();
    ChangeSetting("httpsOnly", "0");
    Check(!shape.empty() && SyncShape() != shape, "a setting changed here shows");
    ChangeSetting("httpsOnly", "1");
    // The same folder from another PC's place: it asks, then takes the bundle.
    LoadSync("Other PC", "two");
    SyncAct("disable", "", {});
    LoadSync("Other PC", "two");
    ChangeSetting("searchEngine", "bing");
    Check(SyncAct("enable", "C:\\OneDrive\\Argo", folder).does.empty(), "another PC's bundle isn't taken unasked");
    bool asks = false;
    for (const SettingRow& row : SettingsRows()) asks |= row.key == "syncUseRemote";
    Check(asks, "Settings asks which sidebar to keep");
    Check(SyncAct("useRemote", "", folder).does == "apply", "chosen, it's applied");
    SyncApplied();
    Check(SearchEngineName() != "bing", "with its settings");
    Check(std::filesystem::exists(data / "sidebar-before-sync.json"), "and the sidebar it replaced is kept");
    Check(SyncAct("poll", "", folder).does.empty(), "and nothing goes back");
    SyncAct("disable", "", {});
    Check(SyncFolder().empty(), "stopped");
  } else {
    Check(SyncAct("enable", "C:\\OneDrive\\Argo", {}).does.empty() && SyncFolder().empty(), "no sync without ArgoCore");
  }

  // Settings > Shortcuts: New Tab takes Find's keys, and shortcuts.json keeps that.
  if (ArgoCoreLoaded()) {
    const std::string actions = "newTab\tNew Tab\t1,84\nfind\tFind\t1,70 0,114\n";
    std::string note;
    Check(ShortcutLines(actions).rfind("newTab\t1,84\t\tCtrl|T\nfind\t1,70 0,114\t\tCtrl|F", 0) == 0, "the keys the shell gave");
    Check(!ChangeShortcuts(actions, "set", "0x0x84", &note) && note == "Hold Ctrl or Alt with that key.", "a bare letter is refused");
    Check(ChangeShortcuts(actions, "set", "0x1x70", &note) && note.find("Find") != std::string::npos, "keys are taken: " + note);
    Check(ShortcutLines(actions).rfind("newTab\t1,70\t\tCtrl|F\nfind\t0,114\t\tF3", 0) == 0, "and have moved: " + ShortcutLines(actions));
    Check(ShortcutsState(actions, "Hello").find("\"note\":\"Hello\"") != std::string::npos, "the page's state has its note");
    Check(ChangeShortcuts(actions, "resetAll", "1", &note) && ShortcutLines(actions).rfind("newTab\t1,84\t", 0) == 0, "and all go back");
  }

  // The first launch's welcome: its page, what it may change, favorites, and done for good.
  if (ArgoCoreLoaded()) {
    const std::string state = WelcomeState({{"Chrome", {{"one", "Chrome"}, {"two", "Work"}}}}, true);
    Check(state.find("2 profiles") != std::string::npos, "the welcome lists a browser");
    const std::string page = WelcomePageUrl(state, "tok");
    Check(IsWelcomePage(page) && !IsBlockListsPage(page), "the welcome page knows itself");
    const auto change = BoostEditorChange(page + "#argo:tok:1:httpsOnly=31", "tok");
    Check(change && change->first == "httpsOnly" && TextFromHex(change->second) == "1", "and gives its changes");
    Check(WelcomeMayChange("httpsOnly", "1") && !WelcomeMayChange("lookout", "0"), "only its own settings");
    Check(WelcomeImported(2, 0, "Edge") == "Brought over 2 bookmarks from Edge.", "an import is said");
    const std::string space = LoadSpaces().front().id;
    const size_t before = SpaceTabs(space).size();
    Check(AddWelcomeFavorites(space, "11", {}) && SpaceTabs(space).size() == before + 1, "a picked site is a favorite");
    ChangeSetting("welcomed", "1");
    Check(!WelcomeDue(), "and the welcome is done");
  } else {
    Check(!WelcomeDue() && WelcomeState({}, false).empty(), "no welcome without ArgoCore");
  }

  // The sidebar with the mouse: a menu's rows, where a drag lands, and a width that is kept.
  if (ArgoCoreLoaded()) {
    const std::vector<SidebarMenuRow> menu = SidebarMenuRows(R"({"kind":"tab","web":true,"others":true})");
    Check(!menu.empty() && menu.front().id == "copyLink" && menu.front().enabled, "a tab's menu starts with its link");
    Check(!menu.empty() && menu.back().id == "archiveBelow" && !menu.back().enabled, "with none below, that row is dimmed");
    Check(FolderPreviewState(R"({"title":"F","dark":false,"now":100,"tabs":[{"id":4,"title":"A","url":"","used":90}]})")
              .find("Just now") != std::string::npos, "a folder's preview says when its tabs were used");
    Check(FolderIcons().empty() && !SetFolderIcon("nothing", "star"), "a folder that isn't there has no icon");
    RecordVisit("https://learned.example/", "Learned");
    RecordPicked("lea", "https://learned.example/");
    RecordCommand("newTab");
    RecordShown("6F1D5C1E-2C5B-4B8E-9C53-0A4F7C0F1D11");
    {
      std::ifstream file(data / "commandbar.json");
      const std::string kept((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
      Check(kept.find("6F1D5C1E") != std::string::npos, "a tab switched to counts");
    }
    RecordVisit("https://linear.app/argo/issue/A-1", "A-1 Fix the sail");
    Check(RecentPagesState(R"({"url":"https://linear.app/argo","title":"Linear","dark":false,"now":0})").find("Fix the sail") !=
              std::string::npos, "a Linear tab lists the issues visited");
    Check(RecentPagesState(R"({"url":"https://a.example/","title":"A","dark":false,"now":0})").empty(), "another site has no card");
    Check(!NewDocumentOf("") && ChangeSetting("newDocument", "|googleDoc"), "no app for new documents until one is chosen");
    const auto document = NewDocumentOf("");
    Check(document && document->command == "New Google Doc" && document->url == "https://doc.new", "the chosen app makes them");
    ChangeSetting("newDocument", "|none");
    const auto feed = SiteCardSourceFor("https://mail.google.com/mail/u/0/#inbox");
    const auto today = SiteCardSourceFor("https://calendar.google.com/calendar/u/0/r");
    Check(feed && feed->url == "https://mail.google.com/mail/u/0/feed/atom" && feed->script.empty(), "Gmail's card reads its feed");
    Check(today && today->url == "https://calendar.google.com/calendar/u/0/embed" &&
              today->script.find("primary/events") != std::string::npos, "Calendar's card reads its embed");
    Check(!SiteCardSourceFor("https://a.example/"), "another site isn't asked");
    Check(LittleSpaceFor("https://little.example/", "none") == "none", "a site without a picked profile opens for the space used last");
    Check(RememberLittleProfile("https://little.example/", "") && !RememberLittleProfile("https://little.example/a", ""), "a picked profile is kept once");
    Check(LittleReload("https://a.example/", "https://login.example/", false) == "https://a.example/" &&
              LittleReload("https://a.example/", "https://a.example/b", true) == "https://a.example/b", "the page it opened loads again, or the one shown");
    const auto outlook = SiteCardSourceFor("https://outlook.live.com/calendar/0/");
    Check(outlook && outlook->outlook && outlook->url == "https://outlook.live.com/mail/0/" && !today->outlook, "Outlook's card reads its page");
    Check(OutlookScript(R"({"request":{"url":"https://outlook.live.com/owa/0/service.svc","headers":{"authorization":"Bearer x"}}})")
                  .find("GetCalendarView") != std::string::npos && OutlookScript("{}").empty(), "with the page's own sign-in");
    Check(OutlookSignedOut("https://login.live.com/") && !OutlookSignedOut("https://outlook.live.com/mail/0/"), "or says to sign in");
    Check(WatchedCalendar("https://calendar.google.com/calendar/u/0/r") && !WatchedCalendar("https://mail.google.com/"), "a calendar counts down");
    ChangeSetting("calendarTimeToNextMeeting", "0");
    Check(!WatchedCalendar("https://calendar.google.com/calendar/u/0/r"), "unless it's turned off");
    ChangeSetting("calendarTimeToNextMeeting", "1");
    Check(CalendarCountdown(R"({"items":[]})").empty(), "with nothing near, it says nothing");
    Check(SiteCardState(R"({"url":"https://mail.google.com/","title":"Gmail","dark":false,"now":0,"status":200,"body":"<feed><entry><title>Sails</title></entry></feed>"})")
                  .find("Sails") != std::string::npos, "unread mail is listed");
    Check(DeleteFromHistory("https://learned.example/") && !DeleteFromHistory("https://learned.example/"), "a suggestion goes once");
    Check(LinkPlace("https://a.example/", 12, false, 1, -1) == "split" && LinkPlace("https://a.example/", 4, false, 1, -1).empty(),
          "Ctrl+Alt opens a link beside the page");
    Check(LittleWindowExpired(7 * 3600) && !LittleWindowExpired(60), "an unused Little Window closes");
    Check(ExportedSpaces("today").find("NETSCAPE-Bookmark-file-1") != std::string::npos, "the spaces export as bookmarks");
    Check(PickTab(3, false, {1, 2, 3}, {}, 1, 0) == std::vector<int>{1, 3}, "a tab picked with Ctrl joins the open one");
    Check(PickTab(1, true, {1, 2, 3}, {3}, 9, 3) == std::vector<int>{1, 2, 3}, "Shift picks the tabs between");
    std::vector<SidebarRowPlace> rows(3);
    for (int i = 0; i < 3; ++i) {
      rows[static_cast<size_t>(i)].key = "t" + std::to_string(i + 1);
      rows[static_cast<size_t>(i)].section = "today";
      rows[static_cast<size_t>(i)].top = 100 + 32 * i;
      rows[static_cast<size_t>(i)].height = 32;
    }
    const std::optional<SidebarLanding> up = SidebarDrop(rows, "t3", 104);
    Check(up && up->section == "today" && up->before == "t1" && up->line == 100, "the last tab lands above the first");
    const std::optional<SidebarLanding> down = SidebarDrop(rows, "t1", 190);
    Check(down && down->before.empty() && down->line == 196, "the first below the last");
    Check(!SidebarDrop(rows, "t2", 130), "and nowhere where it already is");
    Check(KeptSidebarWidth() == 280, "windows.json's width, from the checks above");
    BeginSidebarResize(248);
    Check(SidebarResizedTo(60, 100) == 308 && SaveSidebarWidth(308) && KeptSidebarWidth() == 308, "a width dragged to is kept");
    Check(SidebarResizedTo(-240, 100) == 0, "dragged away, it hides");
  } else {
    Check(SidebarMenuRows("{}").empty() && FolderPreviewState("{}").empty() && RecentPagesState("{}").empty() && SiteCardState("{}").empty() && !WatchedCalendar("https://calendar.google.com/") && CalendarCountdown("{}").empty() && OutlookScript("{}").empty() && !OutlookSignedOut("https://login.live.com/") && ExportedSpaces("").empty() && PickTab(1, false, {1}, {}, 1, 0).empty() && !SidebarDrop({}, "t1", 0) && KeptSidebarWidth() == 0, "no menus or drags without ArgoCore");
  }

  // Agents in Argo: off until turned on, then an agent that connects is answered in the protocol.
  if (ArgoCoreLoaded()) {
    Check(StartAgents("C:\\Argo\\argo-mcp.exe", "argo-mcp-0123456789abcdef", &AgentsSaid), "the agents' server starts");
    ChangeAgents("page", "");
    Check(AgentsSay("state 0 ", "\"enabled\":false"), "agents are off at first");
    Check(AgentsSay("state 0 ", "argo-mcp-0123456789abcdef"), "the page has the entry an agent needs");
    ChangeAgents("enabled", "1");
    Check(AgentsSay("listen 0 ", "true"), "turned on, the pipe opens");
    ChangeAgents("listening", "");
    AgentConnected(7, "publisher:Example", "Editor");
    AgentSaid(7, R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-06-18","capabilities":{},"clientInfo":{"name":"test","version":"1"}}})");
    Check(AgentsSay("line 7 ", "serverInfo"), "an agent is answered");
    AgentLeft(7);
    ChangeAgents("enabled", "0");
    Check(AgentsSay("listen 0 ", "false"), "turned off, it closes");
  } else {
    Check(!StartAgents("argo-mcp.exe", "argo-mcp-0", &AgentsSaid), "no agents without ArgoCore");
  }

  std::filesystem::remove_all(data);
  std::printf("%d checks, %d failed\n", g_checks, g_failures);
  return g_failures == 0 ? 0 : 1;
}
