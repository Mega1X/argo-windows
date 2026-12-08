#include "core/media.h"

#include <cstdlib>

namespace argo::core {

const char kPictureInPictureScript[] = R"JS(((auto, request) => {
  if (document.pictureInPictureElement) return 'ok';
  const area = v => { const r = v.getBoundingClientRect(); return r.width * r.height; };
  const v = [...document.querySelectorAll('video')].filter(v => !v.disablePictureInPicture && v.readyState >= 1)
    .sort((a, b) => ((b.paused ? 0 : 1) - (a.paused ? 0 : 1)) || (area(b) - area(a)))[0];
  if (!v) return 'none';
  return v.requestPictureInPicture().then(() => 'ok', e => e.name + ': ' + e.message);
})(false, true))JS";

const char kPauseMediaScript[] = R"JS((() => {
  let paused = 0, resisted = 0;
  const visit = root => {
    for (const el of root.querySelectorAll('*')) {
      if (el instanceof HTMLMediaElement && !el.paused && !el.ended) {
        el.pause();
        if (el.paused) paused++; else resisted++;
      }
      if (el.shadowRoot) visit(el.shadowRoot);
      if (el.tagName === 'IFRAME' || el.tagName === 'FRAME') {
        try { if (el.contentDocument) visit(el.contentDocument); } catch (e) {}
      }
    }
  };
  visit(document);
  return [paused, resisted];
})())JS";

std::string PictureInPictureNoteFor(const std::string* answer) {
  if (!answer) return "did not answer the Picture in Picture request";
  if (*answer == "ok") return std::string();
  if (*answer == "none") return "has no video for Picture in Picture";
  if (*answer == "video") return "has a video";
  return "refuses Picture in Picture: " + *answer;
}

std::string PauseMediaToastFor(std::string_view answers) {
  int paused = 0, kept = 0;
  size_t start = 0;
  while (start <= answers.size()) {
    size_t end = answers.find('\n', start);
    if (end == std::string_view::npos) end = answers.size();
    const std::string line(answers.substr(start, end - start));
    const size_t tab = line.find('\t');
    if (tab != std::string::npos && tab > 0 && tab + 1 < line.size()) {
      char* rest = nullptr;
      const long p = std::strtol(line.c_str(), &rest, 10);
      const long r = rest == line.c_str() + tab ? std::strtol(line.c_str() + tab + 1, &rest, 10) : -1;
      if (p >= 0 && r >= 0 && *rest == '\0') {
        if (r > 0) {
          ++kept;
        } else if (p > 0) {
          ++paused;
        }
      }
    }
    start = end + 1;
  }
  auto tabs = [](int n) { return n == 1 ? std::string("1 Tab") : std::to_string(n) + " Tabs"; };
  if (paused == 0 && kept == 0) return "Nothing Is Playing";
  if (kept == 0) return "Paused " + tabs(paused);
  if (paused == 0) return tabs(kept) + " Kept Playing";
  return "Paused " + tabs(paused) + ", " + std::to_string(kept) + " Kept Playing";
}

}  // namespace argo::core
