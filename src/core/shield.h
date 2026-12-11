// The shield for sites the person doesn't know yet, in the page's own process: a
// renderer Chromium starts without the JavaScript JIT (the site is shielded, so
// its JIT setting is blocked) also gets no WebGPU, as the Mac's engine gives it
// none (patches/cra-site-shield.patch). The JIT's absence also takes WebAssembly.
#pragma once

#include <optional>
#include <string>

namespace argo::core {

// Whether a renderer's --js-flags value (comma-separated V8 flags) runs it
// without the JIT.
bool RendererIsJitless(const std::string& js_flags);

// The renderer's new --disable-blink-features value when it must lose WebGPU:
// `disabled` (what it has, maybe empty) with WebGPU added once. Nothing for a
// renderer with the JIT, or one that already has WebGPU off.
std::optional<std::string> ShieldedBlinkFeatures(const std::string& js_flags, const std::string& disabled);

}  // namespace argo::core
