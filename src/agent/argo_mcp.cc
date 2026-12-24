// argo-mcp.exe: what an agent starts to use Argo (the Mac's `Argo --mcp`). It carries the agent's messages, a line
// each, between its standard input and output and the pipe of the Argo that is running (src/shell/agent_pipe.cc), and
// decides nothing: Argo asks the person before anything runs.
//
//   argo-mcp.exe argo-mcp-<16 hex digits>
#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#if defined(_MSC_VER)
#pragma comment(lib, "advapi32.lib")
#endif

namespace {

constexpr wchar_t kPrefix[] = L"argo-mcp-";
constexpr size_t kLongestLine = 1 << 20;

[[noreturn]] void Fail(const char* why) {
  std::fprintf(stderr, "%s\n", why);
  std::fflush(stderr);
  ExitProcess(1);
}

std::vector<unsigned char> UserOf(HANDLE process) {
  HANDLE token = nullptr;
  std::vector<unsigned char> user;
  if (!OpenProcessToken(process, TOKEN_QUERY, &token)) return user;
  DWORD size = 0;
  GetTokenInformation(token, TokenUser, nullptr, 0, &size);
  user.resize(size);
  if (!size || !GetTokenInformation(token, TokenUser, user.data(), size, &size)) user.clear();
  CloseHandle(token);
  return user;
}

// The pipe is served by a program of the same Windows account: nobody else's can take Argo's place.
bool IsOurs(HANDLE pipe) {
  ULONG pid = 0;
  if (!GetNamedPipeServerProcessId(pipe, &pid)) return false;
  HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  if (!process) return false;
  const std::vector<unsigned char> theirs = UserOf(process), mine = UserOf(GetCurrentProcess());
  CloseHandle(process);
  return !theirs.empty() && !mine.empty() &&
         EqualSid(reinterpret_cast<const TOKEN_USER*>(theirs.data())->User.Sid, reinterpret_cast<const TOKEN_USER*>(mine.data())->User.Sid);
}

// Reads or writes some of the pipe, which both threads use at once.
DWORD Some(HANDLE pipe, HANDLE event, char* data, DWORD size, bool write) {
  OVERLAPPED io{};
  io.hEvent = event;
  const BOOL now = write ? WriteFile(pipe, data, size, nullptr, &io) : ReadFile(pipe, data, size, nullptr, &io);
  DWORD bytes = 0;
  if (!now && GetLastError() != ERROR_IO_PENDING) return 0;
  return GetOverlappedResult(pipe, &io, &bytes, TRUE) ? bytes : 0;
}

// Argo's answers, to the agent, until Argo closes.
DWORD WINAPI Answers(void* argument) {
  HANDLE pipe = argument;
  HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
  HANDLE event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  std::vector<char> buffer(1 << 16);
  std::string first;
  while (const DWORD got = Some(pipe, event, buffer.data(), static_cast<DWORD>(buffer.size()), false)) {
    if (first.size() < 1024) first.append(buffer.data(), (std::min)(got, DWORD{1024}));
    for (DWORD at = 0; at < got;) {
      DWORD wrote = 0;
      if (!WriteFile(out, buffer.data() + at, got - at, &wrote, nullptr) || !wrote) ExitProcess(0);
      at += wrote;
    }
  }
  // Turned away (MCPProtocol.fullCode): the agent has the error, and its log gets the reason.
  if (first.find("\"code\":-32001") != std::string::npos) Fail("Argo already has as many agent connections open as it takes.");
  ExitProcess(0);
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
  const std::wstring name = argc == 2 ? argv[1] : L"";
  const size_t prefix = std::size(kPrefix) - 1;
  if (name.size() != prefix + 16 || name.compare(0, prefix, kPrefix) != 0 ||
      name.find_first_not_of(L"0123456789abcdef", prefix) != std::wstring::npos) {
    Fail("argo-mcp.exe is started by agents: add Argo to one in Argo's Settings, under Agents in Argo.");
  }
  const std::wstring path = L"\\\\.\\pipe\\" + name;
  HANDLE pipe = INVALID_HANDLE_VALUE;
  for (int i = 0; i < 20 && pipe == INVALID_HANDLE_VALUE; ++i) {
    // Argo learns who is asking, and can do nothing as them.
    pipe = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                       FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr);
    if (pipe == INVALID_HANDLE_VALUE) {
      if (GetLastError() != ERROR_PIPE_BUSY) break;
      WaitNamedPipeW(path.c_str(), 500);
    }
  }
  if (pipe == INVALID_HANDLE_VALUE) {
    Fail("Argo isn't open, or Agents in Argo is off. Open Argo and turn it on in Settings, under Agents in Argo.");
  }
  if (!IsOurs(pipe)) Fail("Another Windows account holds Argo's connection.");

  HANDLE answers = CreateThread(nullptr, 0, Answers, pipe, 0, nullptr);
  HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
  HANDLE event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  auto send = [&](std::string line) {
    line += '\n';
    for (size_t at = 0; at < line.size();) {
      const DWORD wrote = Some(pipe, event, line.data() + at, static_cast<DWORD>((std::min)(line.size() - at, size_t{1} << 16)), true);
      if (!wrote) return false;
      at += wrote;
    }
    return true;
  };
  std::vector<char> buffer(1 << 16);
  std::string pending;
  DWORD got = 0;
  for (bool open = true; open && ReadFile(in, buffer.data(), static_cast<DWORD>(buffer.size()), &got, nullptr) && got;) {
    pending.append(buffer.data(), got);
    size_t from = 0;
    for (size_t end; open && (end = pending.find('\n', from)) != std::string::npos; from = end + 1) {
      std::string line = pending.substr(from, end - from);
      if (!line.empty() && line.back() == '\r') line.pop_back();
      // An empty line would tell Argo that the agent is done.
      if (!line.empty()) open = send(std::move(line));
    }
    pending.erase(0, from);
    if (pending.size() > kLongestLine) open = false;
  }
  // The agent has nothing more to say; what it asked is still answered, and then Argo closes the pipe.
  send(std::string());
  WaitForSingleObject(answers, INFINITE);
  return 0;
}
