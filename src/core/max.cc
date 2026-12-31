#include "core/max.h"

namespace argo::core {

std::string MaxExplanation(const ModelState& model) {
  const std::string without = " Until then, Ask About This Page shows passages from the page.";
  if (model.setting_up) return "Setting up Windows' on-device model for Argo.";
  // A setup that failed over an earlier one that still works takes nothing away.
  if (!model.setup_error.empty() && !ModelReady(model)) {
    if (model.setup_error == "trust: declined") {
      return "Windows' on-device model needs your permission once to set up. Turn this off and on to ask again." +
             without;
    }
    return "Argo couldn't set up Windows' on-device model (" + model.setup_error + ")." + without;
  }
  if (!model.checked) return "Max features run on Windows' on-device model, so nothing is sent anywhere.";
  if (!model.identity) {
    return "Turning this on sets up Windows' on-device model for Argo. Windows asks once for permission.";
  }
  if (model.state == "ready") {
    return "Max features run on Windows' on-device model on this PC, so the model sends nothing anywhere.";
  }
  if (model.state == "notReady") {
    return "Windows is still getting its on-device model ready. Max features use it once it's ready." + without;
  }
  if (model.state == "notSupported") {
    return "Max features run on Windows' on-device model, which needs a Copilot+ PC." + without;
  }
  if (model.state == "disabledByUser") {
    return "Max features run on Windows' on-device model, which is off in Windows Settings, Privacy & security, "
           "Text and image generation." + without;
  }
  if (model.state == "osUpdateNeeded") {
    return "Max features run on Windows' on-device model, which needs a newer Windows. Windows Update has it." +
           without;
  }
  if (model.state == "capabilityMissing") {
    return "Windows hasn't given Argo its on-device model on this PC." + without;
  }
  return "Windows' on-device model isn't available right now." + without;
}

}  // namespace argo::core
