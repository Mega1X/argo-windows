#include "shell/site_shield.h"

#include <map>

#include "core/address.h"
#include "core/argocore.h"
#include "include/base/cef_logging.h"

namespace argo {
namespace {

constexpr cef_content_setting_types_t kGuards[] = {CEF_CONTENT_SETTING_TYPE_USB_GUARD, CEF_CONTENT_SETTING_TYPE_HID_GUARD,
                                                   CEF_CONTENT_SETTING_TYPE_SERIAL_GUARD};

// What this run set for a profile's site or origin, by profile folder ("" for one in
// memory, which is never remembered: a new incognito profile starts with none).
std::map<std::string, bool>& Set() {
  static std::map<std::string, bool> set;
  return set;
}

}  // namespace

void ShieldContext(CefRefPtr<CefRequestContext> context) {
  if (!context) return;
  const bool on = core::ShieldOn();
  const cef_content_setting_values_t value = on ? CEF_CONTENT_SETTING_VALUE_BLOCK : CEF_CONTENT_SETTING_VALUE_DEFAULT;
  context->SetContentSetting(CefString(), CefString(), CEF_CONTENT_SETTING_TYPE_JAVASCRIPT_JIT, value);
  for (cef_content_setting_types_t guard : kGuards) context->SetContentSetting(CefString(), CefString(), guard, value);
  LOG(WARNING) << "shield: new sites " << (on ? "shielded" : "not shielded, ArgoCore isn't loaded");
}

void ShieldNavigation(CefRefPtr<CefRequestContext> context, const std::string& url, bool trace) {
  if (!context || !core::ShieldOn()) return;
  const std::string origin = core::OriginOf(url);
  if (origin.empty()) return;  // http(s) pages only
  const core::ShieldDecision decision = core::ShieldFor(url);
  if (decision.site.empty()) return;
  const bool open = !decision.shielded;
  const std::string profile = context->GetCachePath().ToString();
  // Chromium decides the JIT by the site's process (scheme and registrable domain);
  // devices by the asking origin.
  const std::string site_url = url.substr(0, url.find(':')) + "://" + decision.site + "/";
  auto apply = [&](const std::string& key) {
    if (profile.empty()) return true;
    auto [it, added] = Set().emplace(profile + "\t" + key, open);
    if (!added && it->second == open) return false;
    it->second = open;
    return true;
  };
  if (apply("jit\t" + site_url)) {
    context->SetContentSetting(site_url, CefString(), CEF_CONTENT_SETTING_TYPE_JAVASCRIPT_JIT,
                               open ? CEF_CONTENT_SETTING_VALUE_ALLOW : CEF_CONTENT_SETTING_VALUE_DEFAULT);
  }
  if (apply("devices\t" + origin)) {
    for (cef_content_setting_types_t guard : kGuards) {
      context->SetContentSetting(origin + "/", CefString(), guard,
                                 open ? CEF_CONTENT_SETTING_VALUE_ASK : CEF_CONTENT_SETTING_VALUE_DEFAULT);
    }
  }
  if (trace) {
    const cef_content_setting_values_t jit =
        context->GetContentSetting(site_url, site_url, CEF_CONTENT_SETTING_TYPE_JAVASCRIPT_JIT);
    LOG(WARNING) << "check: shield " << (open ? "open " + decision.reason : std::string("shielded")) << " "
                 << decision.site << ": jit "
                 << (jit == CEF_CONTENT_SETTING_VALUE_ALLOW ? "allow" : jit == CEF_CONTENT_SETTING_VALUE_BLOCK ? "block" : "other");
  }
}

}  // namespace argo
