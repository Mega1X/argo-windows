// Argo's side of argo-model.exe (src/model): Windows' on-device model for Max, run beside argo.exe and only while
// Max is on. Each request runs argo-model.exe off the UI thread and comes back on it. Nothing reaches the network.
#pragma once

#include <functional>
#include <string>

#include "core/max.h"

namespace argo {

class ModelBridge {
 public:
  // What argo-model.exe last said.
  static const core::ModelState& State();
  // Asks argo-model.exe for the model's state; `done` runs on the UI thread afterwards, and once more when Windows
  // has first had to fetch its model.
  static void Refresh(std::function<void()> done);
  // Gives argo-model.exe its package identity (Windows may ask once, as administrator), then asks for the state.
  static void SetUp(std::function<void()> done);
  // Asks the model `request` (ArgoCore's AskModelRequest); `done` gets argo-model.exe's line ({"ok", "status",
  // "text", "error"}, empty when it didn't run) on the UI thread.
  static void Ask(const std::string& request, std::function<void(const std::string&)> done);
};

}  // namespace argo
