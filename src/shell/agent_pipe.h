// Where agents on this PC connect (the Mac's MCPListener and MCPPeer): a named pipe only this Windows account can
// open, never a network port. argo-mcp.exe (src/agent) carries an agent's messages here, a line each. Everything
// here may be called from any thread, and the handlers are called from the pipe's own.
#pragma once

#include <functional>
#include <string>

namespace argo {

class AgentPipe {
 public:
  struct Handlers {
    // An agent's connection: who started its bridge (its publisher when signed, else its path) and the app that runs in.
    std::function<void(long long client, const std::string& signer, const std::string& via)> connected;
    // A line; an empty one once the agent has nothing more to say.
    std::function<void(long long client, const std::string& line)> received;
    std::function<void(long long client)> disconnected;
  };

  // The pipe's name for this data folder, without \\.\pipe\.
  static std::string NameFor(const std::string& data_folder);
  // Starts taking connections; what went wrong, or nothing.
  static std::string Start(const std::string& name, Handlers handlers);
  static void Stop();
  static void Send(long long client, const std::string& line);
  static void Close(long long client);
};

}  // namespace argo
