// Who started an agent's bridge (src/shell/agent_pipe.cc).
#pragma once

#include <string_view>

namespace argo::core {

// Whether the program of this file name ("node.exe") runs other people's scripts and commands, so that who it is says
// nothing about which agent it runs. Also argo-mcp.exe itself, which is all there is when its parent has gone.
bool IsSharedLauncher(std::string_view file_name);

}  // namespace argo::core
