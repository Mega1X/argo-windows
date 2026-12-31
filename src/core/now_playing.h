// The sidebar's cards for what plays in tabs out of sight (the Mac's NowPlaying and PlayerCardSession): one for each tab
// that made a sound its page can stop, playing or paused, until it ends or is dismissed. The Mac's engine reports the
// page's media session; CEF doesn't, so the shell asks the page's own media elements.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace argo::core {

// Functions the page's media elements are asked with (`this` is a list of them, from DevTools' Runtime.queryObjects, so
// ones the page never put in its document count too). The first answers "playing", "paused" or "": a sound of five
// seconds or less, a silent video and one that ended are nothing to control. The second plays or pauses, and answers
// as the first.
extern const char kMediaStateFunction[];
extern const char kMediaToggleFunction[];

enum class PlayState { kUnknown, kPlaying, kPaused, kGone };

struct PlayingTab {
  int tab = 0;
  PlayState state = PlayState::kUnknown;
  std::string media;  // DevTools' name for the page's list of media elements, once asked for
  bool sounded = true;  // the page started a sound since the list was made: another element may be playing
  bool waiting = false; // its answer is on its way
  int quiet = 0;        // answers in a row without media
};

// Whether that answer only says the list is out of date: it is made again, and the page asked once more.
bool WantsNewList(PlayingTab& playing, const std::string& answer);
// Takes the page's answer. One without media only counts the second time: the next song of a list has a moment's
// silence before it.
void TakePlayAnswer(PlayingTab& playing, const std::string& answer);

// The cards to show: tabs that aren't on screen and have something to control, oldest first, the newest `kMostCards`.
constexpr size_t kMostCards = 3;
std::vector<int> PlayingCards(const std::vector<PlayingTab>& playing, const std::vector<int>& on_screen);

// How long until the shell asks again, in ms. A paused page isn't asked: the engine says when it sounds again.
constexpr int kPlayAskMs = 1500;
bool AsksAgain(const PlayingTab& playing);

}  // namespace argo::core
