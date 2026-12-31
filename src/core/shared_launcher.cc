#include "core/shared_launcher.h"

#include <string>

namespace argo::core {

bool IsSharedLauncher(std::string_view file_name) {
  std::string name(file_name);
  for (char& c : name) {
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
  }
  if (name.size() > 4 && name.compare(name.size() - 4, 4, ".exe") == 0) name.resize(name.size() - 4);
  // "python3.12" and "pythonw" are python.
  if (name.rfind("python", 0) == 0) return true;
  for (const std::string_view shared :
       {"argo-mcp", "bash", "bun", "cmd", "conhost", "cscript", "deno", "explorer", "java", "javaw", "node",
        "openconsole", "perl", "php", "powershell", "pwsh", "py", "pyw", "ruby", "services", "sh", "svchost", "uv",
        "uvx", "wscript", "wsl", "zsh"}) {
    if (name == shared) return true;
  }
  return false;
}

}  // namespace argo::core
