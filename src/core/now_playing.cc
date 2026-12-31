#include "core/now_playing.h"

#include <algorithm>

namespace argo::core {

// A sound of five seconds or less is a page's ping, unless it goes round and round.
// The list holds the elements' prototypes too, whose properties throw.
#define ARGO_MEDIA_STATE                                                                                          \
  "const of=list=>{const out=[];for(const e of list){try{if(typeof e.paused==='boolean')out.push(e)}catch{}}"     \
  "return out};"                                                                                                  \
  "const heard=e=>!e.muted&&e.volume>0&&!e.ended&&(e.loop||!(e.duration<=5));"                                              \
  "const live=e=>heard(e)&&!e.paused&&e.readyState>1,held=e=>heard(e)&&e.paused&&e.currentTime>0;"                \
  "const say=all=>all.some(live)?'playing':all.some(held)?'paused':'';"

const char kMediaStateFunction[] = "function(){" ARGO_MEDIA_STATE "return say(of(this))}";

// Paused, the one it paused last time plays on, or the one furthest in.
const char kMediaToggleFunction[] =
    "async function(){" ARGO_MEDIA_STATE
    "const all=of(this),on=all.filter(live);"
    "if(on.length){this.argoPaused=on;for(const e of on)e.pause();return say(all)}"
    "const back=(this.argoPaused||[]).filter(held),rest=all.filter(held).sort((a,b)=>b.currentTime-a.currentTime);"
    "for(const e of back.length?back:rest.slice(0,1)){try{await e.play()}catch{}}"
    "return say(all)}";

#undef ARGO_MEDIA_STATE

bool WantsNewList(PlayingTab& playing, const std::string& answer) {
  const bool old = playing.sounded && !playing.media.empty() && answer != "playing";
  playing.sounded = false;
  if (old) playing.media.clear();
  return old;
}

void TakePlayAnswer(PlayingTab& playing, const std::string& answer) {
  if (answer == "playing" || answer == "paused") {
    playing.state = answer == "playing" ? PlayState::kPlaying : PlayState::kPaused;
    playing.quiet = 0;
    return;
  }
  if (++playing.quiet >= 2) playing.state = PlayState::kGone;
}

std::vector<int> PlayingCards(const std::vector<PlayingTab>& playing, const std::vector<int>& on_screen) {
  std::vector<int> cards;
  for (const PlayingTab& p : playing) {
    if (p.state != PlayState::kPlaying && p.state != PlayState::kPaused) continue;
    if (std::find(on_screen.begin(), on_screen.end(), p.tab) == on_screen.end()) cards.push_back(p.tab);
  }
  if (cards.size() > kMostCards) cards.erase(cards.begin(), cards.end() - static_cast<std::ptrdiff_t>(kMostCards));
  return cards;
}

bool AsksAgain(const PlayingTab& playing) {
  return playing.state == PlayState::kUnknown || playing.state == PlayState::kPlaying ||
         (playing.state == PlayState::kPaused && playing.quiet > 0);
}

}  // namespace argo::core
