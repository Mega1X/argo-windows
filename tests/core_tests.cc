// Tests for the decisions in src/core. They need no CEF and no window:
//   cmake -S . -B build-core -DARGO_CORE_ONLY=ON && cmake --build build-core && ctest --test-dir build-core
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "core/address.h"
#include "core/capture.h"
#include "core/find.h"
#include "core/incognito.h"
#include "core/media.h"
#include "core/downloads.h"
#include "core/profile.h"
#include "core/save_page.h"
#include "core/shield.h"
#include "core/max.h"
#include "core/space_icon.h"
#include "core/start_page.h"
#include "core/about.h"
#include "core/app_menu.h"
#include "core/essentials.h"
#include "core/little.h"
#include "core/bar_reveal.h"
#include "core/gestures.h"
#include "core/video_ad.h"
#include "core/now_playing.h"
#include "core/row_look.h"
#include "core/scroll_thumb.h"
#include "core/shared_launcher.h"
#include "core/update_signature.h"
#include "core/tabs.h"
#include "core/zoom.h"

using namespace argo::core;

namespace {

int g_failures = 0;
int g_checks = 0;

void Check(bool ok, const char* expr, const char* file, int line) {
  ++g_checks;
  if (!ok) {
    ++g_failures;
    std::fprintf(stderr, "%s:%d: failed: %s\n", file, line, expr);
  }
}

template <typename A, typename B>
void CheckEq(const A& a, const B& b, const char* expr, const char* file, int line) {
  ++g_checks;
  if (!(a == b)) {
    ++g_failures;
    std::fprintf(stderr, "%s:%d: failed: %s\n", file, line, expr);
  }
}

#define CHECK(x) Check((x), #x, __FILE__, __LINE__)
#define CHECK_EQ(a, b) CheckEq((a), (b), #a " == " #b, __FILE__, __LINE__)

void TypedAddresses() {
  CHECK(LooksLikeUrl("example.com"));
  CHECK(LooksLikeUrl("  example.com/path?q=1  "));
  CHECK(LooksLikeUrl("https://example.com"));
  CHECK(LooksLikeUrl("localhost:3000"));
  CHECK(LooksLikeUrl("192.168.1.1:8080/admin"));
  CHECK(LooksLikeUrl("about:blank"));
  CHECK(LooksLikeUrl("sub.domain.co.uk:443"));
  CHECK(!LooksLikeUrl(""));
  CHECK(!LooksLikeUrl("how tall is everest"));
  CHECK(!LooksLikeUrl("3.14"));         // a number, not a site
  CHECK(!LooksLikeUrl("chapter-2.16")); // a TLD is never all digits
  CHECK(!LooksLikeUrl("hello"));
}

void AddressesGetSchemes() {
  CHECK_EQ(FromInput("example.com"), std::string("https://example.com"));
  CHECK_EQ(FromInput("localhost:3000"), std::string("http://localhost:3000"));
  CHECK_EQ(FromInput("10.0.0.1"), std::string("http://10.0.0.1"));
  CHECK_EQ(FromInput("http://a.b"), std::string("http://a.b"));
  CHECK_EQ(FromInput("about:blank"), std::string("about:blank"));
}

void SearchesAreEscaped() {
  CHECK_EQ(SearchUrl(SearchEngine::kGoogle, "a&b c+d"),
           std::string("https://www.google.com/search?q=a%26b%20c%2Bd"));
  CHECK_EQ(SearchUrl(SearchEngine::kDuckDuckGo, "caf\xC3\xA9"),
           std::string("https://duckduckgo.com/?q=caf%C3%A9"));
  CHECK_EQ(NavigationFor("  ", SearchEngine::kGoogle), std::string());
  CHECK_EQ(NavigationFor("3.14", SearchEngine::kBing),
           std::string("https://www.bing.com/search?q=3.14"));
  CHECK_EQ(NavigationFor("example.com", SearchEngine::kKagi), std::string("https://example.com"));
}

void PageArguments() {
  CHECK_EQ(FirstPageArgument({}), std::string());
  CHECK_EQ(FirstPageArgument({"https://example.com/"}), std::string("https://example.com/"));
  CHECK_EQ(FirstPageArgument({"--lang=en-US", "-v", " ", "example.com", "other.com"}),
           std::string("example.com"));
  CHECK_EQ(FirstPageArgument({"--remote-debugging-port=9222"}), std::string());
  // A file Windows opens with Argo (Default apps), as its address.
  CHECK_EQ(FirstPageArgument({"C:\\Users\\Ana\\My Page #1.html"}),
           std::string("file:///C:/Users/Ana/My%20Page%20%231.html"));
  CHECK_EQ(FileUrlForPath("\\\\server\\share\\a.htm"), std::string("file://server/share/a.htm"));
  CHECK_EQ(FileUrlForPath("d:/x/100%.html"), std::string("file:///d:/x/100%25.html"));
  CHECK_EQ(FileUrlForPath("example.com"), std::string());
  CHECK_EQ(FileUrlForPath("https://example.com/"), std::string());
}

void Hosts() {
  CHECK_EQ(HostOf("https://user@www.example.com:8443/a?b#c"), std::string("www.example.com"));
  CHECK_EQ(HostOf("http://example.com"), std::string("example.com"));
  CHECK_EQ(HostOf("about:blank"), std::string());
  // Clear Cookies and Refresh's origin: scheme, host and a port only when given.
  CHECK_EQ(OriginOf("https://user@www.example.com:8443/a?b#c"), std::string("https://www.example.com:8443"));
  CHECK_EQ(OriginOf("http://example.com/path"), std::string("http://example.com"));
  CHECK_EQ(OriginOf("https://[::1]:3000/"), std::string("https://[::1]:3000"));
  CHECK_EQ(OriginOf("https://[::1]/"), std::string("https://[::1]"));
  CHECK_EQ(OriginOf("data:text/html,x"), std::string());
  CHECK_EQ(OriginOf("https://"), std::string());
}

void PasteLines() {
  // Paste and Go reads the clipboard on one line, as ArgoCore's PasteAndGo.line does.
  CHECK_EQ(PasteLine("example.com"), std::string("example.com"));
  CHECK_EQ(PasteLine("  https://example.com/a\r\n"), std::string("https://example.com/a"));
  CHECK_EQ(PasteLine("calm\nbrowsers\t\t2026"), std::string("calm browsers 2026"));
  CHECK_EQ(PasteLine(" \n\t"), std::string());
  CHECK_EQ(PasteLine(std::string(2048, 'a')).size(), size_t{2048});
  CHECK_EQ(PasteLine(std::string(2049, 'a')), std::string());
  // Characters, not bytes: 2,048 two-byte letters still fit.
  std::string accents;
  for (int i = 0; i < 2048; ++i) accents += "\xC3\xA9";
  CHECK_EQ(PasteLine(accents).size(), size_t{4096});
}

void Windows() {
  // New Window opens on the first space no window shows; none left, a new one.
  CHECK(FreeSpace({"a", "b", "c"}, {"a"}) == std::optional<std::string>("b"));
  CHECK(FreeSpace({"a", "b", "c"}, {"b", "a"}) == std::optional<std::string>("c"));
  CHECK(!FreeSpace({"a"}, {"a"}));
  CHECK(!FreeSpace({}, {}));
  // It goes down and right of the window it came from, back to the corner when it wouldn't fit.
  const WindowSpot next = CascadedSpot({100, 50}, 1280, 820, {0, 0}, 1920, 1040);
  CHECK(next.x == 132 && next.y == 82);
  const WindowSpot wrapped = CascadedSpot({620, 100}, 1280, 820, {0, 0}, 1920, 1040);
  CHECK(wrapped.x == 0 && wrapped.y == 132);
  const WindowSpot other = CascadedSpot({1950, 30}, 1280, 820, {1920, 0}, 2560, 1400);
  CHECK(other.x == 1982 && other.y == 62);
  // About and the like open in the middle of the screen Argo is on, a second one too.
  const WindowSpot second = CenteredSpot(440, 300, {2560, 100}, 2560, 1400);
  CHECK(second.x == 3620 && second.y == 650);
  const WindowSpot left = CenteredSpot(440, 300, {-1920, 0}, 1920, 1040);
  CHECK(left.x == -1180 && left.y == 370);
  const WindowSpot big = CenteredSpot(1440, 900, {1920, 0}, 1024, 720);
  CHECK(big.x == 1920 && big.y == 0);
}

void RestoredFrames() {
  // A window comes back where it was while enough of its title bar is on a screen.
  CHECK(FrameShows({100, 100}, 1400, 880, {0, 0}, 1920, 1040));
  CHECK(FrameShows({1800, 100}, 1400, 880, {0, 0}, 1920, 1040));
  CHECK(FrameShows({-8, -8}, 1936, 1056, {0, 0}, 1920, 1040));  // as Windows keeps a maximized one
  CHECK(FrameShows({2000, 100}, 1280, 820, {1920, 0}, 2560, 1400));
  // A screen that's gone, a title bar above the top, a window off to the side: centred instead.
  CHECK(!FrameShows({3000, 100}, 1280, 820, {0, 0}, 1920, 1040));
  CHECK(!FrameShows({100, -200}, 1280, 820, {0, 0}, 1920, 1040));
  CHECK(!FrameShows({1880, 100}, 1280, 820, {0, 0}, 1920, 1040));
  CHECK(!FrameShows({100, 100}, 0, 0, {0, 0}, 1920, 1040));
}

void MediaCommands() {
  // Picture in Picture and Pause All Media without ArgoCore: the Mac's notes and toasts.
  const std::string ok = "ok", none = "none", refused = "NotAllowedError: no";
  CHECK_EQ(PictureInPictureNoteFor(&ok), std::string());
  CHECK_EQ(PictureInPictureNoteFor(&none), std::string("has no video for Picture in Picture"));
  CHECK_EQ(PictureInPictureNoteFor(nullptr), std::string("did not answer the Picture in Picture request"));
  CHECK_EQ(PictureInPictureNoteFor(&refused), std::string("refuses Picture in Picture: NotAllowedError: no"));
  CHECK_EQ(PauseMediaToastFor(""), std::string("Nothing Is Playing"));
  CHECK_EQ(PauseMediaToastFor("0\t0\n-\n"), std::string("Nothing Is Playing"));
  CHECK_EQ(PauseMediaToastFor("1\t0"), std::string("Paused 1 Tab"));
  CHECK_EQ(PauseMediaToastFor("2\t0\n0\t0\n3\t0"), std::string("Paused 2 Tabs"));
  CHECK_EQ(PauseMediaToastFor("0\t1"), std::string("1 Tab Kept Playing"));
  CHECK_EQ(PauseMediaToastFor("1\t0\n1\t1"), std::string("Paused 1 Tab, 1 Kept Playing"));
  CHECK(std::string(kPauseMediaScript).find(".play(") == std::string::npos);
  CHECK(std::string(kPictureInPictureScript).find("requestPictureInPicture") != std::string::npos);
}

void SavePageNames() {
  // Save Page As without ArgoCore: the same names and formats as ArgoCore's SavePage.
  CHECK_EQ(SavePageNameFor("Example Domain"), std::string("Example Domain.mhtml"));
  CHECK_EQ(SavePageNameFor(""), std::string("Page.mhtml"));
  CHECK_EQ(SavePageNameFor("a/b:c"), std::string("a-b-c.mhtml"));
  CHECK_EQ(SavePageNameFor("What? \"Yes\" <no> a|b *c\\d"), std::string("What- -Yes- -no- a-b -c-d.mhtml"));
  CHECK_EQ(SavePageNameFor("Wait..."), std::string("Wait.mhtml"));
  CHECK_EQ(SavePageNameFor(std::string(300, 'x')), std::string(120, 'x') + ".mhtml");
  CHECK(SavePageSingleFileFor("C:\\a\\Example.mhtml"));
  CHECK(!SavePageSingleFileFor("Example.HTML"));
  CHECK(!SavePageSingleFileFor("Example.htm"));
}

void IncognitoCommands() {
  // New Incognito Window without ArgoCore: the same commands left out as ArgoCore's IncognitoWindow.
  for (const char* id : {"newSpace", "editSpace", "deleteSpace", "newProfile", "spaceEngine:google", "pinTab", "favoriteTab",
                         "newFolder", "addSplitView", "reopenClosedTab", "importBookmarks", "shareFavorites"}) {
    CHECK(!IncognitoAllowsFor(id));
  }
  for (const char* id : {"newTab", "newWindow", "newIncognitoWindow", "closeTab", "find", "copyURL", "settings", "quit"}) {
    CHECK(IncognitoAllowsFor(id));
  }
  // Its look is dark: a near-black sidebar under light text.
  CHECK(std::string(kIncognitoSidebar) == "#1B1922");
  CHECK(std::string(kIncognitoInk).starts_with("#F"));
}

void DuplicatePlaces() {
  // As the Mac's duplicateTab: after the tab, after its split, a favorite's copy in Today.
  CHECK(DuplicatePlaceFor("today", false) == DuplicatePlace::kAfter);
  CHECK(DuplicatePlaceFor("pinned", false) == DuplicatePlace::kAfter);
  CHECK(DuplicatePlaceFor("today", true) == DuplicatePlace::kAfterSplit);
  CHECK(DuplicatePlaceFor("favorite", false) == DuplicatePlace::kTodayEnd);
  CHECK(DuplicatePlaceFor("favorite", true) == DuplicatePlace::kTodayEnd);
}

void QuoteLinks() {
  // Copy URL as Quote without ArgoCore: the words in curly quotes, then a link that scrolls to them.
  CHECK_EQ(QuoteLinkFor("Calm private browsing", "https://example.com/a#top"),
           std::string("\xE2\x80\x9C" "Calm private browsing\xE2\x80\x9D\nhttps://example.com/a#:~:text=Calm%20private%20browsing"));
  CHECK_EQ(QuoteLinkFor("  one,\n two -  three\t", "https://example.com/"),
           std::string("\xE2\x80\x9C" "one, two - three\xE2\x80\x9D\nhttps://example.com/#:~:text=one%2C%20two%20%2D%20three"));
  CHECK_EQ(QuoteLinkFor("w1 w2 w3 w4 w5 w6 w7 w8 w9 w10 w11 w12", "https://example.com/"),
           std::string("\xE2\x80\x9C" "w1 w2 w3 w4 w5 w6 w7 w8 w9 w10 w11 w12\xE2\x80\x9D\n"
                       "https://example.com/#:~:text=w1%20w2%20w3%20w4%20w5,w8%20w9%20w10%20w11%20w12"));
  CHECK_EQ(QuoteLinkFor(" \n ", "https://example.com/"), std::string());
}

void MarkdownLinks() {
  // Copy URL as Markdown without ArgoCore: the name, the title, the host, as the sidebar names the tab.
  CHECK_EQ(MarkdownLinkFor("", "Example Domain", "https://example.com/"), std::string("[Example Domain](https://example.com/)"));
  CHECK_EQ(MarkdownLinkFor("Docs", "Example Domain", "https://example.com/"), std::string("[Docs](https://example.com/)"));
  CHECK_EQ(MarkdownLinkFor("", "", "https://www.example.com/a"), std::string("[www.example.com](https://www.example.com/a)"));
  CHECK_EQ(MarkdownLinkFor("", "", "file:///C:/a.txt"), std::string("[file:///C:/a.txt](file:///C:/a.txt)"));
}

void TabLabels() {
  CHECK_EQ(TabLabel("Example Domain", "https://example.com/"), std::string("Example Domain"));
  CHECK_EQ(TabLabel("", "https://www.example.com/a"), std::string("example.com"));
  CHECK_EQ(TabLabel("https://example.com/", "https://example.com/"), std::string("example.com"));
  CHECK_EQ(TabLabel("", "about:blank"), std::string("New tab"));
  CHECK_EQ(TabLabel("New tab", StartPageUrl("Good evening")), std::string("New tab"));
  const std::string exactly24(24, 'x');
  CHECK_EQ(TabLabel(exactly24, ""), exactly24);
  CHECK_EQ(TabLabel(std::string(30, 'x'), ""), std::string(23, 'x') + "\xE2\x80\xA6");
  // Never cuts a character in half.
  std::string accents;
  for (int i = 0; i < 30; ++i) accents += "\xC3\xA9";
  const std::string label = TabLabel(accents, "");
  CHECK_EQ(label.size(), size_t{23 * 2 + 3});
}

void SidebarRowLook() {
  CHECK(FillOfRow(true, true) == RowFill::kShown);  // the shown tab keeps its colour under the pointer
  CHECK(FillOfRow(false, true) == RowFill::kPointed);
  CHECK(FillOfRow(false, false) == RowFill::kPlain);
  CHECK(!RowOffersClose(false, false, false));
  CHECK(RowOffersClose(true, false, false));
  CHECK(RowOffersClose(false, true, false));
  CHECK(RowOffersClose(false, false, true));  // from the keyboard
  for (int scale = 1; scale <= 3; ++scale) {
    const int wide = kRowEdge * scale, high = kRowCorner * scale;
    const auto corner = RowCornerPixels(scale, false, false, {10, 20, 30});
    CHECK(corner.size() == static_cast<size_t>(wide * high * 4));
    CHECK(corner[0] == 30 && corner[1] == 20 && corner[2] == 10 && corner[3] == 255);  // outside the curve
    CHECK(corner[corner.size() - 1] == 0);                                              // inside it
    // The other corners are the same one, turned.
    const auto turned = RowCornerPixels(scale, true, true, {10, 20, 30});
    bool same = true;
    for (int at = 0; at < wide * high; ++at) same &= corner[at * 4 + 3] == turned[(wide * high - 1 - at) * 4 + 3];
    CHECK(same);
    for (const RowGlyph glyph : {RowGlyph::kRing, RowGlyph::kPlus, RowGlyph::kOpen, RowGlyph::kClosed,
                                RowGlyph::kPause, RowGlyph::kPlay, RowGlyph::kDot}) {
      const auto pixels = RowGlyphPixels(scale, glyph, {200, 100, 50});
      const int side = kGlyphSide * scale;
      CHECK(pixels.size() == static_cast<size_t>(side * side * 4));
      bool premultiplied = true, drawn = false;
      for (size_t at = 0; at < pixels.size(); at += 4) {
        premultiplied &= pixels[at] <= pixels[at + 3] && pixels[at + 1] <= pixels[at + 3] && pixels[at + 2] <= pixels[at + 3];
        drawn |= pixels[at + 3] > 100;
      }
      CHECK(premultiplied && drawn && pixels[3] == 0);
    }
  }
}

void SpaceSwipes() {
  // `n` turns of `right` and `down`, 10 ms apart, from `at`: the spaces they change, one after the other.
  const auto turns = [](SpaceSwipe& swipe, double right, double down, int n, double& at, bool shift = false) {
    int sum = 0;
    for (int i = 0; i < n; ++i) sum += swipe.Wheel(right, down, shift, at += .01).spaces;
    return sum;
  };
  double at = 1;
  {
    SpaceSwipe swipe;
    CHECK(turns(swipe, 30, 2, 40, at) == 1);          // one space, however long the swipe
    for (double left = 28; left > 1; left *= .8) CHECK(swipe.Wheel(left, 0, false, at += .01).spaces == 0);  // running out
    CHECK(turns(swipe, -30, 0, 10, at) == -1);        // the fingers are back before it has rested
    at += .3;
    CHECK(turns(swipe, 30, 0, 10, at) == 1);
  }
  {
    SpaceSwipe swipe;
    CHECK(turns(swipe, 3, 30, 20, at) == 0);          // the list's own scrolling
    CHECK(!swipe.Wheel(200, 0, false, at += .01).taken);  // and what drifts sideways in it
    at += .3;
    CHECK(swipe.Wheel(30, 0, false, at).taken);
  }
  {
    SpaceSwipe swipe;                                 // a mouse, with Shift
    CHECK(swipe.Wheel(0, 120, true, at += 1).spaces == 0);
    CHECK(swipe.Wheel(0, 120, true, at += .1).spaces == 1);
    CHECK(swipe.Wheel(0, 120, true, at += 1).spaces == 0);  // slow notches never add up
    CHECK(swipe.Wheel(0, -120, true, at += 1).spaces == 0 && swipe.Wheel(0, -120, true, at += .1).spaces == -1);
    CHECK(!swipe.Wheel(0, 120, false, at += 1).taken);  // without it the list scrolls
  }
  // Where a video ad's Skip button asks for its press.
  CHECK(SkipSpot("1040,543") == std::make_pair(1040, 543));
  for (const char* wrong : {"", "1040", "1040,", ",5", "-1,5", "10,5x", "1e3,5", "99999999999,5", "1,2,3"}) CHECK(!SkipSpot(wrong));
  const std::string script = PinchScript("mark-1:");
  CHECK(script.find("'mark-1:in'") != std::string::npos && script.find("passive: true") != std::string::npos);
}

void NowPlayingCards() {
  PlayingTab song;
  song.tab = 1;
  CHECK(AsksAgain(song) && PlayingCards({song}, {}).empty());  // nothing known yet
  song.media = "list";
  song.sounded = false;
  TakePlayAnswer(song, "playing");
  CHECK(PlayingCards({song}, {}) == std::vector<int>{1} && PlayingCards({song}, {1}).empty());
  // Between two songs the page has nothing for a moment.
  TakePlayAnswer(song, "");
  CHECK(PlayingCards({song}, {}) == std::vector<int>{1} && AsksAgain(song));
  TakePlayAnswer(song, "playing");
  TakePlayAnswer(song, "");
  CHECK(song.state == PlayState::kPlaying);
  TakePlayAnswer(song, "");
  CHECK(song.state == PlayState::kGone && PlayingCards({song}, {}).empty() && !AsksAgain(song));
  // Paused it keeps its card, and its page is left alone.
  TakePlayAnswer(song, "paused");
  CHECK(PlayingCards({song}, {}) == std::vector<int>{1} && !AsksAgain(song));
  // A new sound may be a new element's: the list is made again, once.
  song.sounded = true;
  CHECK(!WantsNewList(song, "playing") && song.media == "list");
  song.sounded = true;
  CHECK(WantsNewList(song, "paused") && song.media.empty() && !WantsNewList(song, ""));
  // The newest three.
  std::vector<PlayingTab> many;
  for (int tab = 1; tab <= 5; ++tab) {
    PlayingTab one;
    one.tab = tab;
    TakePlayAnswer(one, tab == 4 ? "paused" : "playing");
    many.push_back(one);
  }
  CHECK((PlayingCards(many, {5}) == std::vector<int>{2, 3, 4}));
}

void ClosingTabs() {
  const std::vector<int> tabs = {1, 2, 3};
  CHECK(CloseSuccessor<int>(2, 3, tabs) == std::optional<int>(3));  // back to the one shown before
  CHECK(CloseSuccessor<int>(2, std::nullopt, tabs) == std::optional<int>(1));  // left neighbour
  CHECK(CloseSuccessor<int>(1, std::nullopt, tabs) == std::optional<int>(2));  // else right
  CHECK(CloseSuccessor<int>(2, 9, tabs) == std::optional<int>(1));  // previous already closed
  CHECK(CloseSuccessor<int>(2, 2, tabs) == std::optional<int>(1));
  CHECK(!CloseSuccessor<int>(1, std::nullopt, {1}).has_value());     // last tab
}

void ClosingTheLastTab() {
  CHECK(AfterPageGone(true, false) == AfterPage::kNothing);
  CHECK(AfterPageGone(false, false) == AfterPage::kNewTab);  // Argo stays open
  CHECK(AfterPageGone(false, true) == AfterPage::kCloseWindow);
  CHECK(AfterPageGone(true, true) == AfterPage::kNothing);  // it waits for the others
  CHECK(CloseKeepsTab(true, false));    // the only new tab
  CHECK(!CloseKeepsTab(true, true));
  CHECK(!CloseKeepsTab(false, false));  // the only page gives way to a new tab
}

void IconBoxKeepsOneEmoji() {
  const std::string globe = "\xF0\x9F\x8C\x90", party = "\xF0\x9F\x8E\x89", joiner = "\xE2\x80\x8D";
  CHECK(IconTyped("", globe) == globe);
  CHECK(IconTyped(globe, globe + party) == party);  // typed after it
  CHECK(IconTyped(globe, party + globe) == party);  // and before it
  CHECK(IconTyped(globe, globe + " ") == globe);
  CHECK(IconTyped(globe, "") == "");
  CHECK(IconTyped(globe, party) == party);  // typed over it
  CHECK(IconTyped("W", "We") == "e");
  // One emoji in parts: a sun and its look, a hand and its skin tone, a family, a flag.
  const std::string sun = "\xE2\x98\x80", look = "\xEF\xB8\x8F";
  CHECK(IconTyped(sun, sun + look) == sun + look);
  const std::string hand = "\xF0\x9F\x91\x8B", tone = "\xF0\x9F\x8F\xBD";
  CHECK(IconTyped(hand, hand + tone) == hand + tone);
  const std::string man = "\xF0\x9F\x91\xA8", girl = "\xF0\x9F\x91\xA7";
  CHECK(IconTyped(man, man + joiner) == man + joiner);
  CHECK(IconTyped(man + joiner, man + joiner + girl) == man + joiner + girl);
  const std::string n = "\xF0\x9F\x87\xB3", o = "\xF0\x9F\x87\xB4";
  CHECK(IconTyped(n, n + o) == n + o);
  CHECK(IconTyped(n + o, n + o + n) == n);  // another flag starts
}

std::string PercentDecode(const std::string& s) {
  std::string out;
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '%' && i + 2 < s.size()) {
      out += static_cast<char>(std::stoi(s.substr(i + 1, 2), nullptr, 16));
      i += 2;
    } else {
      out += s[i];
    }
  }
  return out;
}

void MaxExplains() {
  ModelState model;
  CHECK(MaxExplanation(model).find("nothing is sent anywhere") != std::string::npos);
  model.checked = true;
  CHECK(MaxExplanation(model).find("Windows asks once") != std::string::npos);
  model.identity = true;
  model.state = "ready";
  CHECK(ModelReady(model) && MaxExplanation(model).find("sends nothing anywhere") != std::string::npos);
  model.state = "notSupported";
  CHECK(!ModelReady(model) && MaxExplanation(model).find("Copilot+ PC") != std::string::npos);
  CHECK(MaxExplanation(model).find("shows passages from the page") != std::string::npos);
  model.state = "disabledByUser";
  CHECK(MaxExplanation(model).find("Text and image generation") != std::string::npos);
  model.setup_error = "trust: declined";
  CHECK(MaxExplanation(model).find("permission once") != std::string::npos);
  model.setup_error = "register: 0x80073CF0";
  CHECK(MaxExplanation(model).find("(register: 0x80073CF0)") != std::string::npos);
  // An update of the package that failed, with the model still there from the setup before.
  model.state = "ready";
  CHECK(MaxExplanation(model).find("sends nothing anywhere") != std::string::npos);
  model.setting_up = true;
  CHECK(MaxExplanation(model) == "Setting up Windows' on-device model for Argo.");
  // No word of a cloud service, a key or an account, in any case.
  for (const char* state :
       {"ready", "notReady", "notSupported", "disabledByUser", "osUpdateNeeded", "capabilityMissing", "unavailable"}) {
    ModelState m;
    m.checked = m.identity = true;
    m.state = state;
    const std::string text = MaxExplanation(m);
    CHECK(text.find("key") == std::string::npos && text.find("cloud") == std::string::npos &&
          text.find("account") == std::string::npos && text.find('!') == std::string::npos);
  }
}

void AskPage() {
  const std::string url = AskPageUrl("a5k0", false);
  CHECK(IsAskPage(url) && !IsBuiltInPage(url) && !IsBoostEditorPage(url));
  const std::string html = PercentDecode(url);
  CHECK(html.find("<title>Ask About This Page</title>") != std::string::npos);
  CHECK(html.find("const token=\"a5k0\";const first=\"ask\";let n=0;") != std::string::npos);
  CHECK(PercentDecode(AskPageUrl("a5k0", true)).find("const first=\"summary\"") != std::string::npos);
  CHECK(html.find(">Find passages</button>") != std::string::npos && html.find("@ASK@") == std::string::npos);
  const std::string model = PercentDecode(AskPageUrl("a5k0", false, true));
  CHECK(model.find(">Ask</button>") != std::string::npos && model.find("own model on this PC") != std::string::npos);
  CHECK(model.find("@FOOTER@") == std::string::npos);
  using Request = std::optional<std::pair<std::string, std::string>>;
  // "bird counts?" and "Énergie" as the page's hex.
  CHECK(AskPageRequest(url + "#argo:a5k0:1:ask=6269726420636f756e74733f", "a5k0") == Request({"ask", "bird counts?"}));
  CHECK(AskPageRequest(url + "#argo:a5k0:2:find=c389", "a5k0") == Request({"find", "\xc3\x89"}));
  CHECK(AskPageRequest(url + "#argo:a5k0:3:summary=1", "a5k0") == Request({"summary", "1"}));
  CHECK(!AskPageRequest(url + "#argo:a5k0:4:ask=", "a5k0"));
  CHECK(!AskPageRequest(url + "#argo:a5k0:5:ask=6g", "a5k0"));
  CHECK(!AskPageRequest(url + "#argo:a5k0:6:hue=1", "a5k0"));
  CHECK(!AskPageRequest(url + "#argo:0000:1:summary=1", "a5k0"));
  CHECK(!AskPageRequest("https://example.com/#argo:a5k0:1:summary=1", "a5k0"));
  // The answer is read as JSON: a passage can't end or run script.
  const std::string update = AskPageUpdate(R"x({"passages":["</script><script>alert(1)"]})x");
  CHECK(update.find("JSON.parse(") != std::string::npos && update.find("</script>") == std::string::npos);
}

void BoostEditorPage() {
  const std::string state = R"({"name":"</script>","fonts":[],"cases":[]})";
  const std::string url = BoostEditorPageUrl(state, "b00s");
  CHECK(IsBoostEditorPage(url) && !IsBuiltInPage(url) && !IsLibraryPage(url));
  const std::string html = PercentDecode(url);
  CHECK(html.find("<title>Boost</title>") != std::string::npos);
  CHECK(html.find("\"</script>\"") == std::string::npos);  // the state can't end the page's script
  CHECK(html.find(";const token=\"b00s\";let n=0;") != std::string::npos);
  CHECK(html.find("id=\"zap\"") != std::string::npos && html.find("function argoState(s)") != std::string::npos);
  using Change = std::optional<std::pair<std::string, std::string>>;
  CHECK(BoostEditorChange(url + "#argo:b00s:1:hue=180", "b00s") == Change({"hue", "180"}));
  CHECK(BoostEditorChange(url + "#argo:b00s:2:code=617b7dx", "b00s") == Change({"code", "617b7dx"}));
  CHECK(!BoostEditorChange(url + "#argo:b00s:3:font=-1", "b00s"));  // not the page's own
  CHECK(!BoostEditorChange(url + "#argo:0000:1:hue=180", "b00s"));
  CHECK(!BoostEditorChange("https://example.com/#argo:b00s:1:hue=180", "b00s"));
  // The stylesheet from Argo's world: adopted once, replaced, cleared; nothing made just to clear it.
  const std::string sheet = BoostSheetScript("html { filter: invert(1) }</style>");
  CHECK(sheet.find("new CSSStyleSheet()") != std::string::npos && sheet.find("</style>") == std::string::npos);
  CHECK(sheet.find("if(false)return;") != std::string::npos);
  CHECK(BoostSheetScript("").find("if(true)return;") != std::string::npos);
}

void ThemeEditorPage() {
  const std::string url = ThemeEditorPageUrl(R"({"name":"</script>","presets":[]})", "th3m");
  CHECK(IsThemeEditorPage(url) && !IsBoostEditorPage(url) && !IsBuiltInPage(url));
  const std::string html = PercentDecode(url);
  CHECK(html.find("\"</script>\"") == std::string::npos);
  CHECK(html.find(";const token=\"th3m\";let n=0;") != std::string::npos && html.find("@STATE@") == std::string::npos);
  using Change = std::optional<std::pair<std::string, std::string>>;
  CHECK(BoostEditorChange(url + "#argo:th3m:1:pad=120x30", "th3m") == Change({"pad", "120x30"}));
  CHECK(!BoostEditorChange(url + "#argo:0000:1:pad=120x30", "th3m"));
  // A live folder's two pages.
  for (const std::string& live : {LiveFolderPageUrl(R"({"title":"</script>"})", "l1ve"), NewLiveFolderPageUrl("[]", "l1ve")}) {
    const std::string folder = FolderPreviewPageUrl(R"({"title":"@STATE@","dark":false,"tabs":[]})", "tok");
    CHECK(IsFolderPreviewPage(folder) && !IsWelcomePage(folder) && !IsBuiltInPage(folder));
    const auto menu = BoostEditorChange(folder + "#argo:tok:1:menu=4x120x88", "tok");
    CHECK(menu && menu->first == "menu" && menu->second == "4x120x88");
    CHECK(!BoostEditorChange(folder + "#argo:other:1:pick=4", "tok"));
    const std::string argo = AppMenuPageUrl(R"({"rows":[{"title":"@STATE@</script>"}]})", "tok");
    CHECK(IsAppMenuPage(argo) && !IsFolderPreviewPage(argo) && !IsBuiltInPage(argo));
    CHECK(BoostEditorChange(argo + "#argo:tok:1:zoom=in", "tok") == Change({"zoom", "in"}));
    CHECK(!BoostEditorChange(argo + "#argo:other:1:run=4", "tok"));
    CHECK(IsLiveFolderPage(live) && !IsLinkRoutesPage(live) && !IsBuiltInPage(live));
    CHECK(BoostEditorChange(live + "#argo:l1ve:2:add=6162x", "l1ve") == Change({"add", "6162x"}));
    CHECK(PercentDecode(live).find("@STATE@") == std::string::npos && PercentDecode(live).find("@TOKEN@") == std::string::npos);
  }
  // Agents in Argo's page; its values come as hex, since an agent's name can be a path.
  const std::string agents = AgentsPageUrl(R"({"agents":[{"name":"</script>@TOKEN@"}]})", "ag3nt");
  CHECK(IsAgentsPage(agents) && !IsLinkRoutesPage(agents) && !IsBuiltInPage(agents));
  CHECK(PercentDecode(agents).find("</script>@") == std::string::npos);
  CHECK(PercentDecode(agents).find("token=\"ag3nt\"") != std::string::npos);
  CHECK(BoostEditorChange(agents + "#argo:ag3nt:3:forget=433a5c61", "ag3nt") == Change({"forget", "433a5c61"}));
  CHECK(TextFromHex("433a5c61") == "C:\\a" && TextFromHex("4").empty() && TextFromHex("zz").empty());
  // Air Traffic Control's page, the same way.
  const std::string routes = LinkRoutesPageUrl(R"({"routes":[],"spaces":[["1","</script>"]]})", "r0ut");
  CHECK(IsLinkRoutesPage(routes) && !IsThemeEditorPage(routes) && !IsBuiltInPage(routes));
  CHECK(PercentDecode(routes).find("\"</script>\"") == std::string::npos);
  CHECK(BoostEditorChange(routes + "#argo:r0ut:1:linkRoutes=7b7d", "r0ut") == Change({"linkRoutes", "7b7d"}));
  // Settings > Shortcuts' page.
  const std::string keys = ShortcutsPageUrl(R"({"actions":[{"name":"</script>@TOKEN@"}]})", "k3ys");
  CHECK(IsShortcutsPage(keys) && !IsLinkRoutesPage(keys) && !IsBuiltInPage(keys));
  CHECK(PercentDecode(keys).find("</script>@") == std::string::npos);
  CHECK(PercentDecode(keys).find("token=\"k3ys\"") != std::string::npos);
  CHECK(BoostEditorChange(keys + "#argo:k3ys:2:set=12x3x84", "k3ys") == Change({"set", "12x3x84"}));
}

void LibraryPage() {
  LibraryList media{"media", "Media", "file", "files", "Search media", {}};
  media.items.push_back({"shot.png", "", "", "data:image/png;base64,AAAA", 1700000000, false});
  media.items.push_back({"</script>.mp4", "", "", "", 1600000000, true});
  LibraryList archive{"archive", "Archived tabs", "tab", "tabs", "Search archived tabs", {}};
  archive.items.push_back({"Example", "", "https://example.com/", "", 1700000000, false});
  const std::string url = LibraryPageUrl({archive, media}, "media", "9c1e");
  CHECK(IsLibraryPage(url) && IsBuiltInPage(url));
  CHECK(!IsSettingsPage(url) && !IsArchivePage(url) && !IsHistoryPage(url));
  const std::string html = PercentDecode(url);
  CHECK(html.find("<title>Library</title>") != std::string::npos);
  CHECK(html.find("</script>.mp4") == std::string::npos);
  CHECK(html.find(R"({title:"shot.png",detail:"",url:"",thumb:"data:image/png;base64,AAAA",date:1700000000,video:false})") !=
        std::string::npos);
  CHECK(html.find(R"(const start="media";const token="9c1e")") != std::string::npos);
  CHECK(html.find("history.replaceState(null,'','#argo:'") != std::string::npos);

  // A picked picture opens the preview over the page instead of another app, which its Open button reaches.
  CHECK(html.find("addEventListener('click',()=>preview(i,m))") != std::string::npos);
  CHECK(html.find("send('mediaopen',set[at][1])") != std::string::npos);
  CHECK(html.find("left:11.5%;right:11.5%;top:12.3%;bottom:12.3%") != std::string::npos);  // MediaPreview's insets
  CHECK(LibraryPreviewUpdate(3, "data:image/png;base64,AA", "Photos") ==
        R"(window.argoPreview&&argoPreview(3,"data:image/png;base64,AA","Photos"))");
  CHECK(LibraryPreviewUpdate(0, "", "</script>") == R"(window.argoPreview&&argoPreview(0,"","\u003c/script\u003e"))");

  // The preview's buttons as UTF-8: \u in a string was one Windows-1252 byte on Windows, which the page drew as "?".
  CHECK(html.find("'ib','\xE2\x9C\x95'") != std::string::npos);   // the close button
  CHECK(html.find("'ib','\xE2\x80\xB9'") != std::string::npos);   // back
  CHECK(html.find("+' \xE2\x86\x97'") != std::string::npos);      // Open's arrow

  // Boosts on the Library page: each row's Delete.
  CHECK(html.find("if(page.id==='boosts')r.append(act('Delete','hide',i))") != std::string::npos);

  // What's pressed comes back with the page's token: a list's verb and an item's place.
  using Action = std::optional<std::pair<std::string, int>>;
  CHECK(LibraryPageAction(url + "#argo:9c1e:1:mediaopen=0", "9c1e") == Action({"mediaopen", 0}));
  CHECK(LibraryPageAction(url + "#argo:9c1e:4:downloadshide=12", "9c1e") == Action({"downloadshide", 12}));
  CHECK(LibraryPageAction(url + "#argo:9c1e:5:mediapreview=1", "9c1e") == Action({"mediapreview", 1}));
  CHECK(LibraryPageAction(url + "#argo:9c1e:6:mediacopy=1", "9c1e") == Action({"mediacopy", 1}));
  CHECK(!LibraryPageAction(url, "9c1e"));
  CHECK(!LibraryPageAction(url + "#argo:0000:1:mediaopen=0", "9c1e"));      // another token
  CHECK(!LibraryPageAction(url + "#argo:9c1e:1:mediaopen=", "9c1e"));       // no item
  CHECK(!LibraryPageAction(url + "#argo:9c1e:1:mediaopen=a1", "9c1e"));     // not a place
  CHECK(!LibraryPageAction(url + "#argo:9c1e:1:mediaopen=99999999", "9c1e"));
  CHECK(!LibraryPageAction("https://example.com/#argo:9c1e:1:mediaopen=0", "9c1e"));
  // And the settings page's address doesn't reach it.
  CHECK(!SettingsPageChange(url + "#argo:9c1e:1:httpsOnly=0", "9c1e"));
}

void ProofDeskPage() {
  const std::string url = ProofDeskPageUrl("<!doctype html><title>Writing desk</title>#1");
  CHECK(IsProofDeskPage(url) && IsBuiltInPage(url) && !IsSettingsPage(url) && !IsTaskManagerPage(url));
  CHECK(url.find('#') == std::string::npos);
  CHECK(PercentDecode(url).find("<title>Writing desk</title>#1") != std::string::npos);
  CHECK(!IsProofDeskPage("https://example.com/") && !IsProofDeskPage("data:text/html,<h1>Writing desk</h1>"));
  CHECK(ProofDeskPageUrl("").empty());
}

void TaskManagerPage() {
  const std::string url = TaskManagerPageUrl("5e2d");
  CHECK(IsTaskManagerPage(url) && IsBuiltInPage(url) && !IsLibraryPage(url) && !IsSettingsPage(url));
  CHECK(PercentDecode(url).find("<title>Task Manager</title>") != std::string::npos);
  CHECK(TaskManagerEnd(url + "#argo:5e2d:1:end=4294967301", "5e2d") == std::optional<long long>(4294967301LL));
  CHECK(!TaskManagerEnd(url + "#argo:0000:1:end=7", "5e2d"));     // another token
  CHECK(!TaskManagerEnd(url + "#argo:5e2d:1:kill=7", "5e2d"));    // not End Process
  CHECK(!TaskManagerEnd(url + "#argo:5e2d:1:end=", "5e2d"));
  CHECK(!TaskManagerEnd("https://example.com/#argo:5e2d:1:end=7", "5e2d"));
  const std::string script = TaskManagerUpdate("2 processes, 1.0 MB", {{"1", "Browser", "Browser", "1.0 MB", "0.0%", "0"},
                                                                       {"7", "Page", "</script>\"", "0.0 MB", "0.0%", "1"},
                                                                       {"short"}});
  CHECK(script.rfind(R"(window.argoTasks&&argoTasks("2 processes, 1.0 MB",[["1","Browser","Browser","1.0 MB","0.0%",false],)", 0) == 0);
  CHECK(script.find(R"("0.0 MB","0.0%",true]]))") != std::string::npos);  // the short row is left out
  CHECK(script.find("</script>") == std::string::npos);
}

void SettingsPage() {
  const std::vector<SettingRow> rows = {
      {"Search", "searchEngine", "choice", "google", "Search engine", "", {{"google", "Google"}, {"kagi", "Kagi"}}},
      {"Connection security", "httpsOnly", "toggle", "1", "Always use secure connections", "Pages </script>", {}}};
  const std::string url = SettingsPageUrl(rows, "7f3a");
  CHECK(IsSettingsPage(url));
  CHECK(IsBuiltInPage(url));
  CHECK(!IsHistoryPage(url) && !IsArchivePage(url) && !IsStartPage(url));
  const std::string html = PercentDecode(url);
  CHECK(html.find("<title>Settings</title>") != std::string::npos);
  CHECK(html.find("</script>\"") == std::string::npos);
  CHECK(html.find(R"(["Search","searchEngine","choice","google","Search engine","",[["google","Google"],["kagi","Kagi"]]])") !=
        std::string::npos);
  CHECK(html.find(R"(const token="7f3a")") != std::string::npos);
  // A change goes out with replaceState: Chromium stops a data: page navigating its fragment.
  CHECK(html.find("history.replaceState(null,'','#argo:'") != std::string::npos);
  CHECK(html.find("location.replace(") == std::string::npos);
  // Without rows (no ArgoCore) it says so.
  CHECK(PercentDecode(SettingsPageUrl({}, "7f3a")).find("be changed in this build") != std::string::npos);

  // A change comes back in the page's own fragment, with the page's token.
  using Change = std::optional<std::pair<std::string, std::string>>;
  CHECK(SettingsPageChange(url + "#argo:7f3a:1:httpsOnly=0", "7f3a") == Change({"httpsOnly", "0"}));
  CHECK(SettingsPageChange(url + "#argo:7f3a:12:clearHistory=", "7f3a") == Change({"clearHistory", ""}));
  CHECK(!SettingsPageChange(url, "7f3a"));
  CHECK(!SettingsPageChange(url + "#argo:0000:1:httpsOnly=0", "7f3a"));          // another token
  CHECK(!SettingsPageChange(url + "#argo:7f3a:1:httpsOnly=0", ""));             // no token yet
  CHECK(!SettingsPageChange(url + "#argo:7f3a:x:httpsOnly=0", "7f3a"));         // not a number
  CHECK(!SettingsPageChange(url + "#argo:7f3a:1:https%20Only=0", "7f3a"));      // not the page's characters
  CHECK(!SettingsPageChange(url + "#argo:7f3a:1:a=b=c", "7f3a"));
  CHECK(!SettingsPageChange("https://example.com/#argo:7f3a:1:httpsOnly=0", "7f3a"));  // not the settings page
}

void HistoryPage() {
  const std::string url = HistoryPageUrl({{"https://example.com/", "Example \"</script><b>\\ \xE2\x80\xA8", 1796000000},
                                          {"https://a.example/", "", 1795990000}});
  CHECK(IsHistoryPage(url));
  CHECK(IsBuiltInPage(url));
  CHECK(!IsStartPage(url));
  CHECK(url.rfind("data:text/html;charset=utf-8,", 0) == 0);
  const std::string html = PercentDecode(url);
  CHECK(html.find("<title>History</title>") != std::string::npos);
  // A title can't end the script or the string it's in.
  CHECK(html.find("</script><b>") == std::string::npos);
  CHECK(html.find(R"(["https://example.com/","Example \"\u003c/script\u003e\u003cb\u003e\\ \u2028",1796000000])") !=
        std::string::npos);
  CHECK(html.find(R"(["https://a.example/","",1795990000])") != std::string::npos);
  CHECK(IsHistoryPage(HistoryPageUrl({})));
  // View Archive…'s page is built the same way, and is Argo's own too.
  const std::string archive = ArchivePageUrl({{"https://example.com/", "Closed", 1796000000}});
  CHECK(IsArchivePage(archive) && IsBuiltInPage(archive) && !IsHistoryPage(archive) && !IsArchivePage(url));
  const std::string archived = PercentDecode(archive);
  CHECK(archived.find("<title>Archive</title>") != std::string::npos);
  CHECK(archived.find("Tabs you close show up here.") != std::string::npos);
  CHECK(archived.find(R"(["https://example.com/","Closed",1796000000])") != std::string::npos);
  CHECK(html.find("Pages you visit show up here.") != std::string::npos);
  CHECK(IsBuiltInPage(StartPageUrl("Hello")));
  CHECK(!IsBuiltInPage("https://example.com/"));
}

void Shortcuts() {
  using Place = std::optional<size_t>;
  CHECK(NumberedTab(1, 3) == Place(0));
  CHECK(NumberedTab(3, 3) == Place(2));
  CHECK(!NumberedTab(4, 3));
  CHECK(NumberedTab(9, 3) == Place(2));  // the last tab
  CHECK(NumberedTab(9, 12) == Place(11));
  CHECK(!NumberedTab(1, 0));
  CHECK(!NumberedTab(0, 3));
  CHECK(NumberedSpace(2, 3) == Place(1));
  CHECK(!NumberedSpace(4, 3));
  CHECK(SteppedSpace(1, 2, 3) == Place(0));   // wraps to the first
  CHECK(SteppedSpace(-1, 0, 3) == Place(2));  // and to the last
  CHECK(SteppedSpace(1, 0, 3) == Place(1));
  CHECK(!SteppedSpace(1, 0, 1));
}

void RecentTabs() {
  // Next Recent Tab without ArgoCore: the same order as ArgoCore's RecentTabOrder.
  using Place = std::optional<size_t>;
  CHECK(RecentTabFor({{0}, {5}, {60}}, 0, 1) == Place(1));
  CHECK(RecentTabFor({{0.01}, {0}, {60}}, 1, 1) == Place(0));  // a second press comes back
  CHECK(RecentTabFor({{0}, {5}, {60}, {30}}, 0, -1) == Place(2));
  CHECK(RecentTabFor({{3, 0, true, false}, {0}, {-1}, {9}}, 1, 1) == Place(3));
  CHECK(RecentTabFor({{3, 0, true, true}, {0}, {9}}, 1, 1) == Place(0));
  CHECK(!RecentTabFor({{0}}, 0, 1));
  CHECK(!RecentTabFor({{0}, {-1}}, 0, 1));
  CHECK(!RecentTabFor({}, 0, 1));
  CHECK(RecentTabFor({{0}, {20, 7}, {2, 7}, {10}}, 0, 1) == Place(2));
  CHECK(RecentTabFor({{0}, {20, 7}, {2, 7}, {10}}, 0, -1) == Place(3));
  CHECK(RecentTabFor({{30}, {0, 7}, {1, 7}}, 1, 1) == Place(0));
}

void ProfileFolder() {
  namespace fs = std::filesystem;
  const auto test = ResolveProfile(std::string("/tmp/argo-test"), std::string("C:/Users/h/AppData/Local"),
                                   std::string("/home/h"));
  CHECK(test.has_value());
  CHECK_EQ(test->data_dir, fs::path("/tmp/argo-test"));
  CHECK_EQ(test->profile_dir, fs::path("/tmp/argo-test") / "Profile");
  CHECK_EQ(test->log_file, fs::path("/tmp/argo-test") / "argo.log");

  const auto win = ResolveProfile(std::string(""), std::string("C:/Users/h/AppData/Local"), std::nullopt);
  CHECK_EQ(win->data_dir, fs::path("C:/Users/h/AppData/Local") / "Argo");

  const auto home = ResolveProfile(std::nullopt, std::nullopt, std::string("/home/h"));
  CHECK_EQ(home->data_dir, fs::path("/home/h") / ".argo");

  CHECK(!ResolveProfile(std::nullopt, std::string(""), std::nullopt).has_value());

  // A user name outside ASCII survives the trip through a path.
  const std::string name = "C:/Users/Hass\xC3\xA1n";
  CHECK_EQ(PathToUtf8(PathFromUtf8(name)), name);
}

void StartPage() {
  const std::string url = StartPageUrl("Good <evening>");
  CHECK(IsStartPage(url));
  CHECK(!IsStartPage("data:text/html,hello"));
  CHECK(url.find("%26lt%3Bevening%26gt%3B") != std::string::npos);  // escaped, then encoded
  CHECK(url.find(' ') == std::string::npos);
  CHECK_EQ(Greeting(8, 0), std::string("Good morning"));
  CHECK_EQ(Greeting(21, 0), std::string("Good evening"));
  CHECK(Greeting(14, 1) != Greeting(14, 2));
  for (int h = 0; h < 24; ++h) {
    const std::string g = Greeting(h, 7);
    CHECK(!g.empty() && g.find('!') == std::string::npos);
  }
}

void FindCounts() {
  // Use Selection to Find takes the selection without what is around it.
  CHECK(SelectionToFind("  Example Domain\n") == "Example Domain");
  CHECK(SelectionToFind("a\n b") == "a\n b");
  CHECK(SelectionToFind(" \r\n\t").empty() && SelectionToFind("").empty());
  CHECK(std::string(kJumpToSelectionScript).find("scrollIntoView({block:'center'})") != std::string::npos);
  CHECK_EQ(FindCountText("domain", 7, 2), std::string("2/7"));
  CHECK_EQ(FindCountText("domain", 0, 0), std::string("0/0"));
  CHECK_EQ(FindCountText("domain", 0, 1), std::string("0/0"));  // a stale ordinal shows no match
  CHECK_EQ(FindCountText("domain", 3, 5), std::string("3/3"));
  CHECK_EQ(FindCountText("domain", std::nullopt, 0), std::string());  // the page hasn't answered
  CHECK_EQ(FindCountText("", 4, 1), std::string());                     // no text, no count
}

void Zoom() {
  CHECK_EQ(ZoomedLevel(0, ZoomStep::kIn), 0.5);    // the Mac's zoom(by: 0.5)
  CHECK_EQ(ZoomedLevel(0.5, ZoomStep::kOut), 0.0);
  CHECK_EQ(ZoomedLevel(3, ZoomStep::kReset), 0.0);
  CHECK_EQ(ZoomPercent(0), std::string("100%"));
  CHECK_EQ(ZoomPercent(0.5), std::string("110%"));
  CHECK_EQ(ZoomPercent(-0.5), std::string("91%"));
  // Never past Chromium's 25% and 500%, however many presses.
  double level = 0;
  for (int i = 0; i < 40; ++i) level = ZoomedLevel(level, ZoomStep::kIn);
  CHECK_EQ(ZoomPercent(level), std::string("500%"));
  CHECK(ZoomedLevel(level, ZoomStep::kOut) < level);
  for (int i = 0; i < 80; ++i) level = ZoomedLevel(level, ZoomStep::kOut);
  CHECK_EQ(ZoomPercent(level), std::string("25%"));
  CHECK(ZoomedLevel(level, ZoomStep::kIn) > level);
}

void DownloadNames() {
  CHECK_EQ(DownloadFileName("report.pdf"), std::string("report.pdf"));
  CHECK_EQ(DownloadFileName("a/b:c.txt"), std::string("a-b-c.txt"));        // as the Mac
  CHECK_EQ(DownloadFileName("..\\..\\evil.exe"), std::string("-..-evil.exe"));  // never another folder
  CHECK_EQ(DownloadFileName("...hidden"), std::string("hidden"));
  CHECK_EQ(DownloadFileName("what?<now>|*.txt"), std::string("what--now---.txt"));
  CHECK_EQ(DownloadFileName("name. "), std::string("name"));
  CHECK_EQ(DownloadFileName("   "), std::string("download"));
  CHECK_EQ(DownloadFileName(""), std::string("download"));
  const std::filesystem::path folder("downloads");
  std::vector<std::filesystem::path> taken = {folder / "report.pdf", folder / "report (1).pdf", folder / "notes"};
  auto exists = [&](const std::filesystem::path& p) {
    return std::find(taken.begin(), taken.end(), p) != taken.end();
  };
  CHECK(DownloadPath(folder, "report.pdf", exists) == folder / "report (2).pdf");
  CHECK(DownloadPath(folder, "notes", exists) == folder / "notes (1)");
  CHECK(DownloadPath(folder, "new.zip", exists) == folder / "new.zip");
  CHECK(DownloadPath(folder, "archive.tar.gz", [](const std::filesystem::path& p) {
          return p.filename() == "archive.tar.gz";
        }) == folder / "archive.tar (1).gz");
}

void DownloadSizes() {
  CHECK_EQ(DownloadBytes(980), std::string("980 bytes"));
  CHECK_EQ(DownloadBytes(12000), std::string("12 KB"));
  CHECK_EQ(DownloadBytes(3000000), std::string("3 MB"));
  CHECK_EQ(DownloadBytes(1200000), std::string("1.2 MB"));
  CHECK_EQ(DownloadBytes(1500000000), std::string("1.5 GB"));
  CHECK_EQ(DownloadBytes(999960), std::string("1 MB"));
}

void ShieldedRenderers() {
  // A renderer Chromium starts without the JIT (a shielded site) loses WebGPU too.
  CHECK(RendererIsJitless("--jitless"));
  CHECK(RendererIsJitless("--expose-gc,--jitless"));
  CHECK(!RendererIsJitless(""));
  CHECK(!RendererIsJitless("--disable-optimizing-compilers"));
  CHECK(!RendererIsJitless("--jitless,--no-jitless"));
  // What it runs takes navigator.gpu away, and nothing else.
  CHECK(std::string(NoWebGpuScript()).find("delete Navigator.prototype.gpu") != std::string::npos);
}

void Captures() {
  CHECK_EQ(FullPageCaptureParams(1280, 900),
           std::string("{\"format\":\"png\",\"captureBeyondViewport\":true,\"clip\":{\"x\":0,\"y\":0,\"width\":1280,\"height\":900,\"scale\":1}}"));
  // A very long page is clipped where the Mac clips it.
  CHECK(FullPageCaptureParams(800, 50000).find("\"height\":16384,") != std::string::npos);
  // Two pixels across, two down: the bottom row comes first.
  const std::vector<std::uint8_t> bgra = {1, 1, 1, 255, 2, 2, 2, 255, 3, 3, 3, 255, 4, 4, 4, 255};
  const std::vector<std::uint8_t> dib = DibFromBgra(2, 2, bgra);
  CHECK_EQ(dib.size(), size_t{40 + 16});
  CHECK_EQ(dib[0], 40);
  CHECK_EQ(dib[4], 2);
  CHECK_EQ(dib[8], 2);
  CHECK_EQ(dib[14], 32);
  CHECK_EQ(dib[40], 3);
  CHECK_EQ(dib[48], 1);
  CHECK(DibFromBgra(2, 2, {1, 2, 3}).empty());
  CHECK(DibFromBgra(0, 2, bgra).empty());
}

}  // namespace

void SplitPanes() {
  auto near = [](const std::vector<double>& got, const std::vector<double>& want) {
    if (got.size() != want.size()) return false;
    for (size_t i = 0; i < got.size(); ++i) {
      if (got[i] < want[i] - 0.01 || got[i] > want[i] + 0.01) return false;
    }
    return true;
  };
  // Equal shares of 1010 less one 10 pt gap.
  CHECK(near(SplitPaneLengths({}, 2, 1010, false), {500, 500}));
  CHECK(near(SplitPaneLengths({-1, -1, -1}, 3, 920, false), {300, 300, 300}));
  // The Mac's widths from a drag, and one stored among none: it keeps its share.
  CHECK(near(SplitPaneLengths({0.3, 0.7}, 2, 1010, false), {300, 700}));
  CHECK(near(SplitPaneLengths({0.5, -1, -1}, 3, 1020, false), {500, 250, 250}));
  // Expanded: the others keep the minimum, 220 (Arc's minimumPaneWidth).
  CHECK(near(SplitPaneLengths({0, 1}, 2, 1210, false), {220, 980}));
  CHECK(near(SplitPaneLengths({0, 1, 0}, 3, 1220, false), {220, 760, 220}));
  // Stacked, a pane above a gap counts it: 210 above, 220 below (1064 pt column, measured on Arc).
  CHECK(near(SplitPaneLengths({0, 1, 0}, 3, 1064, true), {210, 614, 220}));
  // No room for the minimum: equal shares.
  CHECK(near(SplitPaneLengths({0, 1}, 2, 410, false), {200, 200}));
  CHECK(SplitPaneLengths({}, 0, 500, false).empty());
  // Expand Current Split: the pane takes it all; again on the same pane, equal shares on Windows.
  CHECK((ExpandedSplitWidths({}, 2, 1) == std::vector<double>{0, 1}));
  CHECK((ExpandedSplitWidths({0, 1}, 2, 0) == std::vector<double>{1, 0}));
  CHECK(ExpandedSplitWidths({0, 1}, 2, 1).empty());
  CHECK((ExpandedSplitWidths({0.3, 0.7}, 2, 1) == std::vector<double>{0, 1}));
  CHECK((ExpandedSplitWidths({0.3, 0.7}, 2, 5) == std::vector<double>{0.3, 0.7}));
}

void About() {
  CHECK(EngineLabel("156.0.8078.129", "") == "Chromium 156.0.8078.129");
  CHECK(EngineLabel("156.0.8078.129", "156.0.34") == "Chromium 156.0.8078.129 \xC2\xB7 CEF 156.0.34");
  // The Mac's ArgoVersionTests.
  CHECK(VersionLine("0.1.45", "202611161908", "Chromium 158.0.8127.37") ==
        "Argo 0.1.45 (202611161908) \xC2\xB7 Chromium 158.0.8127.37");
  CHECK(VersionLine("dev", "", "Chromium 156.0.8078.129") == "Argo dev \xC2\xB7 Chromium 156.0.8078.129");
  CHECK(VersionLine("0.1.45", "7", "") == "Argo 0.1.45 (7)");
  CHECK(WindowsLabel(10, 0, 26100) == "Windows 11 (10.0.26100)");
  CHECK(WindowsLabel(10, 0, 19045) == "Windows 10 (10.0.19045)");
  CHECK(WindowsLabel(6, 3, 9600) == "Windows 6.3.9600");
  CHECK(BrowserInfo("Argo dev", "Windows 11 (10.0.26100)") == "Argo dev\nWindows 11 (10.0.26100)");
  CHECK(BrowserInfoNotice() == "Copied Argo info");
  CHECK(AboutVersion("0.2.0", "12") == "Version 0.2.0 (12)" && AboutVersion("dev", "") == "Version dev");
  CHECK(AboutUpdates("", "") == "Argo checks for updates once a day");
  CHECK(AboutUpdates("", "Argo is up to date") == "Argo is up to date");
  CHECK(FeedNotice(404, "Couldn't check") == "The newest version isn\xE2\x80\x99t ready to download yet");
  CHECK(FeedNotice(0, "Couldn't check") == "Couldn't check" && FeedNotice(503, "Couldn't check") == "Couldn't check");
  // An update that waits matters more than what a later check said.
  CHECK(AboutUpdates("0.3.0", "Couldn't check") == "Argo 0.3.0 is ready. It installs when you quit");
  CHECK(ReleasesPage("https://github.com/a/b/releases/latest/download/argo-update.json") == "https://github.com/a/b/releases");
  CHECK(ReleasesPage("http://127.0.0.1:8080/update.json").empty() && ReleasesPage("").empty());
}

void Menu() {
  const auto find = [](const std::vector<AppMenuRow>& rows, const std::string& id) {
    return std::find_if(rows.begin(), rows.end(), [&](const AppMenuRow& row) { return row.id == id; });
  };
  AppMenuState state;
  state.page = true;
  state.section = "pinned";
  state.saved = {{7, "Mail", true}, {9, "Notes", false}, {12, "Plans", false}};
  const std::vector<AppMenuRow> rows = AppMenu(state);
  CHECK(rows.front().id == "newTab" && rows.back().id == "quit");
  // The three the button was asked for, at the end where the hand goes.
  CHECK(rows[rows.size() - 4].id == "aboutUpdates" && rows[rows.size() - 3].id == "about");
  // Zoom's buttons and Bookmarks are in the menu itself.
  CHECK(find(rows, "zoom")->enabled);
  const auto bookmarks = std::find_if(rows.begin(), rows.end(), [](const AppMenuRow& row) { return row.title == "Bookmarks"; });
  CHECK(bookmarks != rows.end() && bookmarks->id == ">");
  CHECK(find(rows, "favoriteTab")->title == "Add page to favorites" && find(rows, "pinTab")->title == "Unpin page");
  CHECK(find(rows, "show:7")->title == "Mail" && (find(rows, "show:7") - 1)->title == "Favorites");
  CHECK((find(rows, "show:9") - 1)->title == "Pinned" && (find(rows, "show:9") + 1)->id == "show:12");
  CHECK(find(rows, "importBookmarks") != rows.end() && find(rows, "exportSpaces") != rows.end());
  // A submenu's card is as high as the submenu: Bookmarks has Back, two rows to keep the page, two headings, three saved
  // tabs, Import and Export, and four lines.
  CHECK(AppMenuHeight(rows, static_cast<int>(bookmarks - rows.begin())) == 2 * kAppMenuEdge + 10 * kAppMenuRow + 4 * kAppMenuLine);
  CHECK(AppMenuHeight(rows, 0) == AppMenuHeight(rows));  // not a submenu's row
  CHECK(find(rows, "viewArchive")->keys == "viewHistory");  // History shows View History's keys
  CHECK(find(rows, "captureFullPage")->enabled && find(rows, "newSpace") != rows.end());
  // The touchpad's gestures have their rows too; one space has nowhere to go.
  CHECK(find(rows, "argoSummarizePage")->enabled && !find(rows, "nextSpace")->enabled);
  state.spaces = 2;
  const std::vector<AppMenuRow> two = AppMenu(state);
  CHECK(find(two, "nextSpace")->enabled && find(two, "previousSpace")->enabled);
  state.spaces = 1;
  // Nothing of the whole app has to be typed in the bar.
  for (const char* id : {"newBlankWindow", "newLittleWindow", "closeLittleWindows", "toggleSidebar", "toggleToolbar", "toggleFullScreen", "stayOnTop",
                         "showArchive", "clearArchive", "joinNextMeeting", "pauseAllMedia", "proofDesk", "languageSettings",
                         "setDefaultBrowser"}) {
    CHECK(find(rows, id) != rows.end());
  }

  // The toolbar's switch is in the menu itself, not in a submenu, and says what it does now.
  const auto outside = [&](const std::vector<AppMenuRow>& menu, const std::string& id) {
    const auto at = find(menu, id);
    return at != menu.end() && std::count_if(menu.begin(), at, [](const AppMenuRow& row) { return row.id == ">"; }) ==
                                   std::count_if(menu.begin(), at, [](const AppMenuRow& row) { return row.id == "<"; });
  };
  CHECK(outside(rows, "toggleToolbar") && find(rows, "toggleToolbar")->title == "Show toolbar above the page");
  CHECK(find(rows, "autoHideToolbar") == rows.end());
  state.toolbar = true;
  const std::vector<AppMenuRow> above = AppMenu(state);
  CHECK(outside(above, "toggleToolbar") && find(above, "toggleToolbar")->title == "Hide toolbar");
  CHECK(find(above, "autoHideToolbar")->title == "Hide the toolbar until you need it");
  state.toolbar_hides = true;
  const std::vector<AppMenuRow> floating = AppMenu(state);
  CHECK(find(floating, "autoHideToolbar")->title == "Keep the toolbar in sight");
  state.toolbar = state.toolbar_hides = false;

  // On one of Argo's own pages, what needs a website is there but off.
  const std::vector<AppMenuRow> start = AppMenu(AppMenuState());
  CHECK(find(rows, "capturePage")->enabled && !find(start, "capturePage")->enabled);
  CHECK(!find(start, "captureFullPage")->enabled && !find(start, "share")->enabled && find(start, "print")->enabled);
  CHECK(!find(start, "zoom")->enabled && !find(start, "favoriteTab")->enabled && find(start, "pinTab")->title == "Pin page");

  // An update that waits takes the check's place.
  state.update = "0.3.0";
  const std::vector<AppMenuRow> ready = AppMenu(state);
  CHECK(find(ready, "restartToUpdate")->title == "Restart to update to 0.3.0" && find(ready, "aboutUpdates") == ready.end());

  // An incognito window offers nothing it won't run, and nothing of the person's spaces.
  state.incognito = state.own_space = true;
  const std::vector<AppMenuRow> incognito = AppMenu(state);
  for (const AppMenuRow& row : incognito) CHECK(IncognitoAllowsFor(row.id));
  CHECK(find(incognito, "manageSpaces") == incognito.end() && find(incognito, "importBookmarks") == incognito.end());
  CHECK(find(incognito, "favoriteTab") == incognito.end() && find(incognito, "show:7") == incognito.end());

  // Submenus open and close in turn, and no line starts or ends a menu or follows another.
  for (const std::vector<AppMenuRow>& menu : {rows, above, start, ready, incognito}) {
    bool inside = false;
    std::string before = "-";
    for (const AppMenuRow& row : menu) {
      if (row.id == ">") CHECK(!inside);
      if (row.id == "<") CHECK(inside);
      if (row.id == "-" || row.id == "<") CHECK(before != "-" && before != ">");
      if (row.id == ">" || row.id == "<") inside = row.id == ">";
      before = row.id;
      CHECK(row.title.find('!') == std::string::npos);
    }
    CHECK(!inside);
    // The whole menu shows in the window Argo opens (820 points high), under its button; a lower one scrolls.
    CHECK(AppMenuHeight(menu) <= 820 - 32 - 60);
  }
}

void Essentials() {
  const std::vector<EssentialShortcut> rows = EssentialShortcuts();
  CHECK(rows.size() == 5);
  // The Mac's five, in its order, by the actions whose keys the window shows.
  CHECK(rows[0].title == "Open a New Tab" && rows[0].id == "newTab");
  CHECK(rows[1].title == "Switch to a Recent Tab" && rows[1].id == "recentTab");
  CHECK(rows[2].title == "Copy Page URL" && rows[2].id == "copyURL");
  CHECK(rows[3].title == "Add Split View" && rows[3].id == "addSplitView");
  CHECK(rows[4].title == "Open Little Window" && rows[4].id == "newLittleWindow");
  for (const EssentialShortcut& row : rows) CHECK(!row.detail.empty() && row.detail.find('!') == std::string::npos);
}

void LittleWindows() {
  {
    // The "Open in" menu: every space in order, by emoji and name, the named one ticked.
    const std::vector<OpenInRow> rows =
        OpenInMenu({{"a", "\xF0\x9F\x8C\xB1", "Home"}, {"b", "", "Work"}, {"c", "", ""}}, "b");
    CHECK(rows.size() == 3);
    CHECK(rows[0].space == "a" && rows[0].label == "\xF0\x9F\x8C\xB1 Home" && !rows[0].ticked);
    CHECK(rows[1].label == "Work" && rows[1].ticked);
    CHECK(rows[2].label == "Space" && !rows[2].ticked);
    CHECK(OpenInMenu({}, "a").empty());
  }
  // The Mac's LittleAddressTests.
  CHECK(LittleHost("http://argo-measure.lvh.me:47110/page?e=link1") == "argo-measure.lvh.me");
  CHECK(LittleHost("https://example.com/a/b?c=d#e") == "example.com");
  CHECK(LittleHost("https://example.com") == "example.com");
  CHECK(LittleHost("https://www.example.com/x") == "example.com");
  CHECK(LittleHost("https://wwwx.example.com/") == "wwwx.example.com");
  CHECK(LittleHost("https://news.www.example.com/") == "news.www.example.com");
  CHECK(LittleHost("http://[::1]:8080/index.html") == "[::1]");
  CHECK(LittleHost("https://reader:secret@example.com/feed") == "example.com");
  for (const char* url : {"about:blank", "chrome://version", "file:///Users/me/notes.html", "view-source:https://example.com/"}) {
    CHECK(LittleHost(url).empty());
  }
  CHECK(LittleInsecure("http://argo-measure.lvh.me:47110/page?e=link1"));
  CHECK(LittleInsecure("HTTP://EXAMPLE.COM/"));
  CHECK(!LittleInsecure("https://example.com/"));
  for (const char* url : {"about:blank", "chrome://version", "file:///Users/me/notes.html", "data:text/html,hello", "http:", ""}) {
    CHECK(!LittleInsecure(url));
  }
  // The Mac's LittleWindowLinksTests.
  CHECK(LoadsInLittleWindow("https://example.com/a", false, true));
  CHECK(LoadsInLittleWindow("http://127.0.0.1:8080/page.html?n=2", false, true));
  CHECK(LoadsInLittleWindow("file:///tmp/a.html", false, true));
  CHECK(LoadsInLittleWindow("https://example.com/", true, false));
  CHECK(LoadsInLittleWindow("about:blank", true, false));
  CHECK(!LoadsInLittleWindow("about:blank", false, true));
  CHECK(!LoadsInLittleWindow("javascript:void(0)", false, true));
  CHECK(!LoadsInLittleWindow("not a url", false, true));
  CHECK(!LoadsInLittleWindow("https://example.com/", false, false));
  CHECK(OpenInLabel("Work") == "Open in Work" && OpenInLabel("") == "Open in Space");
  // 1400 by 900, centred; made to fit a small screen, never under 480 by 360.
  {
    // A toolbar that hides: the pointer rests at the top, moves on the bar, and leaves.
    BarReveal bar;
    const auto look = [&bar](int x, int y, int64_t now, bool held = false) { return bar.Look(true, x, y, 800, 30, 46, held, now); };
    CHECK(!look(400, 3, 0) && !look(400, 60, 50) && !look(400, 3, 60) && !look(400, 3, 100));  // a pointer passing by brings no toolbar
    CHECK(look(400, -20, 160));  // one that rests at the top does, over the title bar too
    CHECK(look(400, 60, 1000) && look(400, 80, 1100) && look(400, 40, 1300) && look(400, 80, 1400));  // on it or just off it, it stays
    CHECK(!look(400, 80, 1750));  // away, it goes
    CHECK(!look(900, 3, 2000) && !look(900, 3, 2500) && !look(400, -40, 3000) && !look(400, -40, 3500));  // beside or above the window is away
    CHECK(look(400, 400, 4000, true) && look(400, 400, 5000, true));  // typing in it keeps it out
    CHECK(look(400, 400, 5100) && !look(400, 400, 5500));  // until that ends
    bar.BringOut();
    CHECK(bar.shown() && !(bar.Look(false, 0, 0, 800, 30, 46, false, 6000) && bar.Look(false, 0, 0, 800, 30, 46, false, 6400)));  // no pointer, no toolbar
    // The browser window's: in the sidebar unless it is asked above the page, and always in sight over a split.
    CHECK(ToolbarPlaceFor(false, false, false) == ToolbarPlace::kSidebar && ToolbarPlaceFor(false, true, true) == ToolbarPlace::kSidebar);
    CHECK(ToolbarPlaceFor(true, false, false) == ToolbarPlace::kAbove && ToolbarPlaceFor(true, true, false) == ToolbarPlace::kFloats);
    CHECK(ToolbarPlaceFor(true, true, true) == ToolbarPlace::kAbove);
  }
  const LittleFrame wide = LittleFrameIn(0, 0, 1920, 1040);
  CHECK(wide.width == 1400 && wide.height == 900 && wide.x == 260 && wide.y == 70);
  const LittleFrame small = LittleFrameIn(10, 0, 1280, 680);
  CHECK(small.width == 1280 && small.height == 680 && small.x == 10 && small.y == 0);
  const LittleFrame tiny = LittleFrameIn(0, 0, 300, 200);
  CHECK(tiny.width == 480 && tiny.height == 360);
  // The size it was left at, made to fit too.
  const LittleFrame kept = LittleFrameIn(0, 0, 1920, 1040, 1100, 700);
  CHECK(kept.width == 1100 && kept.height == 700 && kept.x == 410 && kept.y == 170);
  CHECK(LittleFrameIn(0, 0, 1024, 728, 1600, 1000).width == 1024);
}

void ShortAddresses() {
  // At rest the field says whose page it is, and what was searched, not the end or the escapes of a long address.
  CHECK_EQ(ShortAddress("https://www.google.com/search?q=check%20for%20updates"),
           std::string("google.com \xC2\xB7 check for updates"));
  CHECK_EQ(ShortAddress("https://www.google.com/search?sca_esv=1&q=argo+ship&sei=2#top"),
           std::string("google.com \xC2\xB7 argo ship"));
  CHECK_EQ(ShortAddress("https://duckduckgo.com/?q=caf%C3%A9"), std::string("duckduckgo.com \xC2\xB7 caf\xC3\xA9"));
  CHECK_EQ(ShortAddress("https://example.com/"), std::string("example.com"));
  CHECK_EQ(ShortAddress("https://example.com"), std::string("example.com"));
  CHECK_EQ(ShortAddress("https://www.example.com/a%20b/c?d=e#f"), std::string("example.com/a%20b/c"));
  CHECK_EQ(ShortAddress("https://example.com:8443/?q=words"), std::string("example.com:8443"));
  // The host is the real one, and only a search engine's words are read.
  CHECK_EQ(ShortAddress("https://google.com@evil.example/search?q=x"), std::string("evil.example/search"));
  CHECK_EQ(ShortAddress("https://www.com/"), std::string("www.com"));
  // Marks that turn text around, control characters and broken UTF-8 aren't shown as words.
  CHECK_EQ(ShortAddress("https://www.google.com/search?q=a%E2%80%AEb"), std::string("google.com/search"));
  CHECK_EQ(ShortAddress("https://www.google.com/search?q=a%0Ab"), std::string("google.com/search"));
  CHECK_EQ(ShortAddress("https://www.google.com/search?q=%FF"), std::string("google.com/search"));
  // Without https the scheme stays in sight.
  CHECK_EQ(ShortAddress("http://example.com/"), std::string("http://example.com/"));
  CHECK_EQ(ShortAddress("file:///C:/a.html"), std::string("file:///C:/a.html"));
  CHECK_EQ(ShortAddress(""), std::string());
}

void WrappedWords() {
  const auto fits = [](const std::string& line) { return line.size() <= 24; };
  const std::vector<std::string> ready = WrapWords("Argo 0.3.0 is ready. It installs when you quit", fits, 4);
  CHECK(ready.size() == 2 && ready[0] == "Argo 0.3.0 is ready. It" && ready[1] == "installs when you quit");
  CHECK(WrapWords("Page Saved", fits, 4) == std::vector<std::string>{"Page Saved"});
  CHECK(WrapWords("", fits, 4).empty());
  // A word wider than a line has one of its own, and nothing is lost when the lines run out.
  const std::vector<std::string> tight = WrapWords("a-very-long-name-of-a-download.txt is here now and it stays", fits, 2);
  CHECK(tight.size() == 2 && tight[0] == "a-very-long-name-of-a-download.txt" && tight[1] == "is here now and it stays");
}

void MenuButtonWords() {
  CHECK(MenuButtonInFull(272, 0) && MenuButtonInFull(272, 1));
  CHECK(!MenuButtonInFull(180, 0) && !MenuButtonInFull(220, 1));
}

void ScrollThumbs() {
  // No bar around tabs that fit.
  CHECK(ThumbFor(400, 400, 0).length == 0 && ThumbFor(400, 100, 0).length == 0 && ThumbFor(0, 100, 0).length == 0);
  // Half in sight, half as long; at the end it is at the bottom, and no scroll takes it past.
  CHECK(ThumbFor(400, 800, 0).length == 200 && ThumbFor(400, 800, 0).top == 0);
  CHECK(ThumbFor(400, 800, 400).top == 200 && ThumbFor(400, 800, 900).top == 200 && ThumbFor(400, 800, -5).top == 0);
  CHECK(ThumbFor(400, 100000, 0).length == kThumbLeast && ThumbFor(20, 1000, 0).length == 20);
  // Dragged, the list follows it to both ends.
  CHECK(OffsetForThumb(400, 800, 0) == 0 && OffsetForThumb(400, 800, 100) == 200 && OffsetForThumb(400, 800, 200) == 400);
  CHECK(OffsetForThumb(400, 800, 500) == 400 && OffsetForThumb(400, 800, -50) == 0 && OffsetForThumb(400, 300, 50) == 0);
  // The shown tab comes into sight by the least way, and one that is in sight moves nothing.
  CHECK(OffsetToShow(400, 1000, 0, 38, 36) == 0 && OffsetToShow(400, 1000, 300, 350, 36) == 300);
  CHECK(OffsetToShow(400, 1000, 0, 964, 36) == 600 && OffsetToShow(400, 1000, 600, 0, 36) == 0);
}

void SharedLaunchers() {
  for (const char* name : {"node.exe", "Node.EXE", "cmd.exe", "powershell.exe", "python3.12.exe", "pythonw.exe",
                           "argo-mcp.exe", "explorer.exe"}) {
    CHECK(IsSharedLauncher(name));
  }
  for (const char* name : {"claude.exe", "Code.exe", "Cursor.exe", "nodepad.exe", "zed.exe"}) {
    CHECK(!IsSharedLauncher(name));
  }
}

void UpdateSignatures() {
  // Made with openssl over "argo-update\n1.2.3\n<sha>\n".
  const std::string key = "VQHpnJzcLw+XkOOHXwt+zMPgagyU77sI7lXYfjTXqKgNNtO5TNkiLQocXaMZXCFtyj5P/Np0xHlmdwWHswc0ug==";
  const std::string signature = "hVH7+DRYg3PJ8g4m2BFximhEuul/sp1rkz/jE7wRmUnrlIWU44vYV2ccVAbaZU5gnDC6vu5IV30cnLuvyGun+Q==";
  const std::string sha = "9c0d294c05fc1d88d698034609bb81c0c69196327594e4c69d2915c80fd9850c";
#if defined(_WIN32)
  CHECK(UpdateSignatureValid(key, "1.2.3", sha, signature));
#else
  CHECK(!UpdateSignatureValid(key, "1.2.3", sha, signature));
#endif
  CHECK(!UpdateSignatureValid(key, "1.2.4", sha, signature));
  CHECK(!UpdateSignatureValid(key, "1.2.3", std::string(64, '0'), signature));
  CHECK(!UpdateSignatureValid(key, "1.2.3", sha, ""));
  CHECK(!UpdateSignatureValid("", "1.2.3", sha, signature));
}

int main() {
  const std::vector<std::pair<const char*, std::function<void()>>> tests = {
      {"typed addresses", TypedAddresses},
      {"addresses get schemes", AddressesGetSchemes},
      {"searches are escaped", SearchesAreEscaped},
      {"page arguments", PageArguments},
      {"hosts", Hosts},
      {"paste lines", PasteLines},
      {"short addresses", ShortAddresses},
      {"wrapped words", WrappedWords},
      {"markdown links", MarkdownLinks},
      {"quote links", QuoteLinks},
      {"duplicate places", DuplicatePlaces},
      {"media commands", MediaCommands},
      {"save page names", SavePageNames},
      {"incognito commands", IncognitoCommands},
      {"windows", Windows},
      {"shielded renderers", ShieldedRenderers},
      {"captures", Captures},
      {"restored frames", RestoredFrames},
      {"tab labels", TabLabels},
      {"sidebar row look", SidebarRowLook},
      {"the tab list's bar", ScrollThumbs},
      {"the menu button's word", MenuButtonWords},
      {"space swipes", SpaceSwipes},
      {"now playing cards", NowPlayingCards},
      {"closing tabs", ClosingTabs},
      {"closing the last tab", ClosingTheLastTab},
      {"the icon box keeps one emoji", IconBoxKeepsOneEmoji},
      {"shortcuts", Shortcuts},
      {"recent tabs", RecentTabs},
      {"split panes", SplitPanes},
      {"about", About},
      {"argo menu", Menu},
      {"little windows", LittleWindows},
      {"essential shortcuts", Essentials},
      {"history page", HistoryPage},
      {"settings page", SettingsPage},
      {"library page", LibraryPage},
      {"boost editor page", BoostEditorPage},
      {"theme editor page", ThemeEditorPage},
      {"ask page", AskPage},
      {"max explains", MaxExplains},
      {"task manager page", TaskManagerPage},
      {"writing desk page", ProofDeskPage},
      {"profile folder", ProfileFolder},
      {"start page", StartPage},
      {"find counts", FindCounts},
      {"zoom", Zoom},
      {"download names", DownloadNames},
      {"download sizes", DownloadSizes},
      {"shared launchers", SharedLaunchers},
      {"update signatures", UpdateSignatures},
  };
  for (const auto& [name, run] : tests) {
    const int before = g_failures;
    run();
    std::printf("%s %s\n", g_failures == before ? "ok  " : "FAIL", name);
  }
  std::printf("%d checks, %d failed\n", g_checks, g_failures);
  return g_failures == 0 ? 0 : 1;
}
