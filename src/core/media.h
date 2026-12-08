// Picture in Picture and Pause All Media without ArgoCore: the Mac's page
// scripts and toast (PictureInPictureRequest, MediaPause), as C++ stand-ins.
#pragma once

#include <string>
#include <string_view>

namespace argo::core {

// The shown page's video (the playing one, else the largest; never one the page
// opted out) asked for Picture in Picture. Answers "ok", "none" or the refusal.
extern const char kPictureInPictureScript[];
// Every media element that plays in the page (shadow roots and same-origin
// frames too) paused; answers [paused, resisted].
extern const char kPauseMediaScript[];

// The log's line for Picture in Picture's answer (nullptr: none came), empty
// when the video went out.
std::string PictureInPictureNoteFor(const std::string* answer);
// The Mac's toast for the pages' answers, "paused\tresisted" a line each.
std::string PauseMediaToastFor(std::string_view answers);

}  // namespace argo::core
