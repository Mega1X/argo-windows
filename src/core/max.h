// Settings ▸ Max on Windows: what runs where, as the Mac's AppleIntelligenceStatus explains it under its Max
// features. Max features run only on Windows' own on-device model, never a cloud service, so every case but a ready
// model keeps them to what Argo does by itself (Ask About This Page shows the page's passages).
#pragma once

#include <string>

namespace argo::core {

// What argo-model.exe last said: whether it has its package identity, Windows' state for the model ("ready",
// "notReady", "notSupported", "disabledByUser", "osUpdateNeeded", "capabilityMissing", "unavailable"), and the last
// setup's error.
struct ModelState {
  bool checked = false;   // asked at least once
  bool setting_up = false;
  bool identity = false;
  std::string state = "unavailable";
  std::string setup_error;  // empty, or the step and Windows' reason ("trust: declined")
};

// The line Settings ▸ Max shows under its switch for `model`.
std::string MaxExplanation(const ModelState& model);

// Whether Max features may use the model.
inline bool ModelReady(const ModelState& model) { return model.identity && model.state == "ready"; }

}  // namespace argo::core
