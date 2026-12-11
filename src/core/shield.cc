#include "core/shield.h"

#include <sstream>
#include <vector>

namespace argo::core {
namespace {

std::vector<std::string> Pieces(const std::string& list) {
  std::vector<std::string> pieces;
  std::stringstream in(list);
  std::string piece;
  while (std::getline(in, piece, ',')) {
    const size_t start = piece.find_first_not_of(" \t");
    const size_t end = piece.find_last_not_of(" \t");
    if (start != std::string::npos) pieces.push_back(piece.substr(start, end - start + 1));
  }
  return pieces;
}

}  // namespace

bool RendererIsJitless(const std::string& js_flags) {
  // Chromium adds "--jitless" to the renderer's --js-flags (RenderProcessHostImpl::
  // AppendRendererCommandLine); V8 also takes "--no-jitless" to turn it back off,
  // and the last word wins.
  bool jitless = false;
  for (const std::string& flag : Pieces(js_flags)) {
    if (flag == "--jitless") jitless = true;
    if (flag == "--no-jitless" || flag == "--nojitless") jitless = false;
  }
  return jitless;
}

std::optional<std::string> ShieldedBlinkFeatures(const std::string& js_flags, const std::string& disabled) {
  if (!RendererIsJitless(js_flags)) return std::nullopt;
  for (const std::string& feature : Pieces(disabled)) {
    if (feature == "WebGPU") return std::nullopt;
  }
  return disabled.empty() ? std::string("WebGPU") : disabled + ",WebGPU";
}

}  // namespace argo::core
