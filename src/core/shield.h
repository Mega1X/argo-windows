// The shield for sites the person doesn't know yet, in the page's own process: a
// renderer Chromium starts without the JavaScript JIT (the site is shielded, so
// its JIT setting is blocked) also gets no WebGPU, as the Mac's engine means to
// give it none. The JIT's absence already takes WebAssembly.
//
// Chromium 156 has no switch that turns WebGPU off in one renderer (its Blink
// "WebGPU" feature is gone, so --disable-blink-features=WebGPU does nothing), so
// the renderer takes navigator.gpu out of each page's world as it's made.
#pragma once

#include <string>

namespace argo::core {

// Whether a renderer's --js-flags value (comma-separated V8 flags) runs it
// without the JIT.
bool RendererIsJitless(const std::string& js_flags);

// What a shielded renderer runs as each of its frames' worlds is made: the
// WebGPU entry point (navigator.gpu) goes, before the page's own scripts.
const char* NoWebGpuScript();

}  // namespace argo::core
