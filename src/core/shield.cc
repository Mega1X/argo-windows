#include "core/shield.h"

#include <sstream>
#include <vector>

namespace argo::core {

bool RendererIsJitless(const std::string& js_flags) {
  // Chromium adds "--jitless" to the renderer's --js-flags (RenderProcessHostImpl::
  // AppendRendererCommandLine); V8 also takes "--no-jitless" to turn it back off,
  // and the last word wins.
  bool jitless = false;
  std::stringstream in(js_flags);
  std::string flag;
  while (std::getline(in, flag, ',')) {
    const size_t start = flag.find_first_not_of(" \t");
    const size_t end = flag.find_last_not_of(" \t");
    if (start == std::string::npos) continue;
    flag = flag.substr(start, end - start + 1);
    if (flag == "--jitless") jitless = true;
    if (flag == "--no-jitless" || flag == "--nojitless") jitless = false;
  }
  return jitless;
}

const char* NoWebGpuScript() {
  // Navigator's gpu attribute lives on its prototype and, as every WebIDL attribute,
  // can be deleted; the GPU interfaces stay, but nothing hands the page one.
  return "(()=>{try{delete Navigator.prototype.gpu}catch(e){}})()";
}

}  // namespace argo::core
