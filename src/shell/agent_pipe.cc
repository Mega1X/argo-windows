#include "shell/agent_pipe.h"

#include <cstdint>
#include <cstdio>

#include "core/shared_launcher.h"

#if defined(_WIN32)
#include <windows.h>

#include <sddl.h>
#include <softpub.h>
#include <tlhelp32.h>
#include <wincrypt.h>
#include <wintrust.h>

#include <algorithm>
#include <condition_variable>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

#if defined(_MSC_VER)
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "version.lib")
#pragma comment(lib, "wintrust.lib")
#endif
#endif

namespace argo {

// static
std::string AgentPipe::NameFor(const std::string& data_folder) {
  // FNV-1a: two data folders have two pipes, and the same one the same pipe each time, as agents' settings name it.
  std::uint64_t hash = 14695981039346656037ull;
  for (const char c : data_folder) {
    const unsigned char lower = static_cast<unsigned char>(c >= 'A' && c <= 'Z' ? c + 32 : c == '/' ? '\\' : c);
    hash = (hash ^ lower) * 1099511628211ull;
  }
  char hex[17];
  std::snprintf(hex, sizeof hex, "%016llx", static_cast<unsigned long long>(hash));
  return std::string("argo-mcp-") + hex;
}

#if defined(_WIN32)

namespace {

constexpr size_t kLongestLine = 1 << 20;      // MCPProtocol.messageLimit
constexpr size_t kMostWaiting = 64u << 20;    // for an agent that doesn't read
constexpr size_t kMostClients = 40;           // past MCPProtocol.clientLimit, which is told why

std::string Utf8(const std::wstring& wide) {
  if (wide.empty()) return {};
  const int bytes = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
  std::string text(static_cast<size_t>(bytes), '\0');
  WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), text.data(), bytes, nullptr, nullptr);
  return text;
}

class Handle {
 public:
  explicit Handle(HANDLE handle = nullptr) : handle_(handle == INVALID_HANDLE_VALUE ? nullptr : handle) {}
  ~Handle() { if (handle_) CloseHandle(handle_); }
  Handle(const Handle&) = delete;
  Handle& operator=(const Handle&) = delete;
  HANDLE get() const { return handle_; }
  explicit operator bool() const { return handle_ != nullptr; }

 private:
  HANDLE handle_;
};

// ---- Who is on the other end ------------------------------------------------

struct Process {
  DWORD parent = 0;
  std::wstring path;
  unsigned long long started = 0;
};

Process About(DWORD pid) {
  Process process;
  {
    Handle opened(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid));
    if (opened) {
      wchar_t path[4096];
      DWORD length = 4096;
      if (QueryFullProcessImageNameW(opened.get(), 0, path, &length)) process.path.assign(path, length);
      FILETIME made, ended, kernel, user;
      if (GetProcessTimes(opened.get(), &made, &ended, &kernel, &user)) {
        process.started = (static_cast<unsigned long long>(made.dwHighDateTime) << 32) | made.dwLowDateTime;
      }
    }
  }
  Handle all(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
  PROCESSENTRY32W entry{};
  entry.dwSize = sizeof entry;
  if (all && Process32FirstW(all.get(), &entry)) {
    do {
      if (entry.th32ProcessID == pid) process.parent = entry.th32ParentProcessID;
    } while (process.parent == 0 && Process32NextW(all.get(), &entry));
  }
  return process;
}

// The parent, unless its number has gone to a program started since.
DWORD ParentOf(const Process& child) {
  if (!child.parent) return 0;
  const Process parent = About(child.parent);
  return parent.started && child.started && parent.started <= child.started ? child.parent : 0;
}

// Who signed the program, once Windows has checked the signature; empty when it isn't signed.
std::string PublisherOf(const std::wstring& path) {
  WINTRUST_FILE_INFO file{};
  file.cbStruct = sizeof file;
  file.pcwszFilePath = path.c_str();
  WINTRUST_DATA data{};
  data.cbStruct = sizeof data;
  data.dwUIChoice = WTD_UI_NONE;
  data.fdwRevocationChecks = WTD_REVOKE_NONE;
  data.dwUnionChoice = WTD_CHOICE_FILE;
  data.pFile = &file;
  data.dwStateAction = WTD_STATEACTION_VERIFY;
  data.dwProvFlags = WTD_CACHE_ONLY_URL_RETRIEVAL;  // nothing is fetched to find out
  GUID action = WINTRUST_ACTION_GENERIC_VERIFY_V2;
  std::string name;
  const HWND none = static_cast<HWND>(INVALID_HANDLE_VALUE);
  if (WinVerifyTrust(none, &action, &data) == ERROR_SUCCESS) {
    CRYPT_PROVIDER_DATA* provider = WTHelperProvDataFromStateData(data.hWVTStateData);
    CRYPT_PROVIDER_SGNR* signer = provider ? WTHelperGetProvSignerFromChain(provider, 0, FALSE, 0) : nullptr;
    CRYPT_PROVIDER_CERT* certificate = signer ? WTHelperGetProvCertFromChain(signer, 0) : nullptr;
    if (certificate && certificate->pCert) {
      wchar_t text[512];
      const DWORD length = CertGetNameStringW(certificate->pCert, CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, nullptr, text, 512);
      if (length > 1) name = Utf8(std::wstring(text, length - 1));
    }
  }
  data.dwStateAction = WTD_STATEACTION_CLOSE;
  WinVerifyTrust(none, &action, &data);
  return name;
}

// What a program calls itself ("Visual Studio Code"), from its version information.
std::string DescriptionOf(const std::wstring& path) {
  DWORD unused = 0;
  const DWORD size = GetFileVersionInfoSizeW(path.c_str(), &unused);
  if (!size) return {};
  std::vector<unsigned char> info(size);
  if (!GetFileVersionInfoW(path.c_str(), 0, size, info.data())) return {};
  struct Language {
    WORD language, page;
  }* languages = nullptr;
  UINT bytes = 0;
  if (!VerQueryValueW(info.data(), L"\\VarFileInfo\\Translation", reinterpret_cast<void**>(&languages), &bytes) ||
      bytes < sizeof(Language)) {
    return {};
  }
  wchar_t key[64];
  swprintf_s(key, 64, L"\\StringFileInfo\\%04x%04x\\FileDescription", languages[0].language, languages[0].page);
  wchar_t* text = nullptr;
  UINT length = 0;
  if (!VerQueryValueW(info.data(), key, reinterpret_cast<void**>(&text), &length) || length < 2) return {};
  return Utf8(std::wstring(text, wcsnlen(text, length))).substr(0, 60);
}

// Programs that only run others: never the app an agent runs in.
bool IsShell(const std::wstring& path) {
  std::wstring name = path.substr(path.find_last_of(L'\\') + 1);
  std::transform(name.begin(), name.end(), name.begin(), [](wchar_t c) { return c >= L'A' && c <= L'Z' ? static_cast<wchar_t>(c + 32) : c; });
  for (const wchar_t* shell : {L"cmd.exe", L"powershell.exe", L"pwsh.exe", L"conhost.exe", L"openconsole.exe", L"bash.exe",
                               L"node.exe", L"python.exe", L"explorer.exe", L"svchost.exe", L"services.exe"}) {
    if (name == shell) return true;
  }
  return false;
}

std::pair<std::string, std::string> PeerOf(HANDLE pipe) {
  ULONG pid = 0;
  if (!GetNamedPipeClientProcessId(pipe, &pid) || !pid) return {"unknown", ""};
  // The bridge is Argo's own; what started it is the agent.
  Process process = About(pid);
  if (const DWORD parent = ParentOf(process)) process = About(parent);
  std::string signer = "unknown";
  if (!process.path.empty()) {
    const std::string publisher = PublisherOf(process.path);
    signer = publisher.empty() ? "path:" + Utf8(process.path) : "publisher:" + publisher;
  }
  // AgentServer keeps no Allow for these.
  if (process.path.empty() || core::IsSharedLauncher(Utf8(process.path.substr(process.path.find_last_of(L'\\') + 1)))) {
    signer = "shared:" + signer;
  }
  std::string via;
  for (int i = 0; i < 12; ++i) {
    const DWORD parent = ParentOf(process);
    if (!parent) break;
    process = About(parent);
    if (process.path.empty() || IsShell(process.path)) continue;
    via = DescriptionOf(process.path);
    break;
  }
  return {signer, via};
}

// ---- Connections --------------------------------------------------------------

struct Client {
  Client(long long number, HANDLE connected) : id(number), pipe(connected), gone(CreateEventW(nullptr, TRUE, FALSE, nullptr)) {}
  const long long id;
  Handle pipe;
  Handle gone;  // set once the connection is to end
  std::mutex lock;
  std::condition_variable more;
  std::deque<std::string> lines;
  size_t waiting = 0;
  bool closing = false;  // what is in `lines` still goes out
};

struct Server {
  Server(std::string named, AgentPipe::Handlers given)
      : name(std::move(named)), handlers(std::move(given)), stop(CreateEventW(nullptr, TRUE, FALSE, nullptr)) {}
  const std::string name;
  const AgentPipe::Handlers handlers;
  Handle stop;
};

std::mutex g_lock;
std::shared_ptr<Server> g_server;
std::map<long long, std::shared_ptr<Client>> g_clients;
long long g_next = 1;

// One overlapped read or write, until it is done or `end` is set.
bool Done(HANDLE pipe, OVERLAPPED& io, BOOL now, HANDLE end, DWORD* bytes) {
  if (!now && GetLastError() != ERROR_IO_PENDING) return false;
  const HANDLE waits[] = {io.hEvent, end};
  if (WaitForMultipleObjects(2, waits, FALSE, INFINITE) != WAIT_OBJECT_0) {
    CancelIoEx(pipe, &io);
    GetOverlappedResult(pipe, &io, bytes, TRUE);
    return false;
  }
  return GetOverlappedResult(pipe, &io, bytes, FALSE) != FALSE;
}

void Write(std::shared_ptr<Client> client) {
  Handle event(CreateEventW(nullptr, TRUE, FALSE, nullptr));
  for (;;) {
    std::string line;
    {
      std::unique_lock<std::mutex> hold(client->lock);
      client->more.wait(hold, [&] { return client->closing || !client->lines.empty(); });
      if (client->lines.empty()) break;
      line = std::move(client->lines.front());
      client->lines.pop_front();
      client->waiting -= line.size();
    }
    for (size_t at = 0; at < line.size();) {
      OVERLAPPED io{};
      io.hEvent = event.get();
      DWORD wrote = 0;
      const BOOL now = WriteFile(client->pipe.get(), line.data() + at, static_cast<DWORD>((std::min)(line.size() - at, size_t{1} << 16)),
                                 nullptr, &io);
      if (!Done(client->pipe.get(), io, now, client->gone.get(), &wrote) || !wrote) {
        SetEvent(client->gone.get());
        return;
      }
      at += wrote;
    }
  }
  SetEvent(client->gone.get());
}

void Read(std::shared_ptr<Server> server, std::shared_ptr<Client> client) {
  const auto [signer, via] = PeerOf(client->pipe.get());
  server->handlers.connected(client->id, signer, via);
  std::thread writer(Write, client);
  Handle event(CreateEventW(nullptr, TRUE, FALSE, nullptr));
  std::string pending;
  std::vector<char> buffer(1 << 16);
  for (bool open = true; open;) {
    OVERLAPPED io{};
    io.hEvent = event.get();
    DWORD got = 0;
    const BOOL now = ReadFile(client->pipe.get(), buffer.data(), static_cast<DWORD>(buffer.size()), nullptr, &io);
    if (!Done(client->pipe.get(), io, now, client->gone.get(), &got) || !got) break;
    pending.append(buffer.data(), got);
    size_t from = 0;
    for (size_t end; (end = pending.find('\n', from)) != std::string::npos; from = end + 1) {
      std::string line = pending.substr(from, end - from);
      if (!line.empty() && line.back() == '\r') line.pop_back();
      if (line.size() > kLongestLine) { open = false; break; }
      server->handlers.received(client->id, line);
    }
    pending.erase(0, from);
    if (pending.size() > kLongestLine) open = false;
  }
  SetEvent(client->gone.get());
  {
    std::lock_guard<std::mutex> hold(client->lock);
    client->closing = true;
    client->lines.clear();
    client->more.notify_all();
  }
  writer.join();
  {
    std::lock_guard<std::mutex> hold(g_lock);
    g_clients.erase(client->id);
  }
  server->handlers.disconnected(client->id);
}

// Only this account may open the pipe; no other person of the PC, no app in a container.
HANDLE MakePipe(const std::string& name, bool first, DWORD* error) {
  *error = ERROR_ACCESS_DENIED;
  HANDLE opened = nullptr;
  if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &opened)) return INVALID_HANDLE_VALUE;
  Handle token(opened);
  DWORD size = 0;
  GetTokenInformation(token.get(), TokenUser, nullptr, 0, &size);
  std::vector<unsigned char> user(size);
  wchar_t* sid = nullptr;
  if (!size || !GetTokenInformation(token.get(), TokenUser, user.data(), size, &size) ||
      !ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(user.data())->User.Sid, &sid)) {
    return INVALID_HANDLE_VALUE;
  }
  const std::wstring rule = L"D:P(A;;GA;;;" + std::wstring(sid) + L")";
  LocalFree(sid);
  SECURITY_ATTRIBUTES access{sizeof access, nullptr, FALSE};
  if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(rule.c_str(), SDDL_REVISION_1, &access.lpSecurityDescriptor, nullptr)) {
    return INVALID_HANDLE_VALUE;
  }
  const std::wstring path = L"\\\\.\\pipe\\" + std::wstring(name.begin(), name.end());
  const HANDLE pipe = CreateNamedPipeW(path.c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | (first ? FILE_FLAG_FIRST_PIPE_INSTANCE : 0),
                                       PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
                                       PIPE_UNLIMITED_INSTANCES, 1 << 16, 1 << 16, 0, &access);
  *error = pipe == INVALID_HANDLE_VALUE ? GetLastError() : ERROR_SUCCESS;
  LocalFree(access.lpSecurityDescriptor);
  return pipe;
}

void Listen(std::shared_ptr<Server> server, HANDLE first) {
  auto waiting = std::make_unique<Handle>(first);
  Handle event(CreateEventW(nullptr, TRUE, FALSE, nullptr));
  while (WaitForSingleObject(server->stop.get(), 0) != WAIT_OBJECT_0) {
    OVERLAPPED io{};
    io.hEvent = event.get();
    ResetEvent(event.get());
    DWORD unused = 0;
    const BOOL now = ConnectNamedPipe(waiting->get(), &io);
    const bool there = !now && GetLastError() == ERROR_PIPE_CONNECTED;
    if (!there && !Done(waiting->get(), io, now, server->stop.get(), &unused)) {
      if (WaitForSingleObject(server->stop.get(), 0) == WAIT_OBJECT_0) return;
      DisconnectNamedPipe(waiting->get());  // it left before it was taken
      continue;
    }
    // The next one waits before this one is served, so the name is never free for another program.
    DWORD error = 0;
    auto next = std::make_unique<Handle>(MakePipe(server->name, false, &error));
    while (!*next) {
      if (WaitForSingleObject(server->stop.get(), 1000) == WAIT_OBJECT_0) return;
      next = std::make_unique<Handle>(MakePipe(server->name, false, &error));
    }
    HANDLE taken = nullptr;
    DuplicateHandle(GetCurrentProcess(), waiting->get(), GetCurrentProcess(), &taken, 0, FALSE, DUPLICATE_SAME_ACCESS);
    waiting = std::move(next);
    if (!taken) continue;
    std::shared_ptr<Client> client;
    {
      std::lock_guard<std::mutex> hold(g_lock);
      client = std::make_shared<Client>(g_next++, taken);
      if (g_server != server || g_clients.size() >= kMostClients) continue;  // closes it
      g_clients[client->id] = client;
    }
    std::thread(Read, server, client).detach();
  }
}

}  // namespace

// static
std::string AgentPipe::Start(const std::string& name, Handlers handlers) {
  Stop();
  DWORD error = 0;
  const HANDLE first = MakePipe(name, true, &error);
  if (first == INVALID_HANDLE_VALUE) {
    return error == ERROR_ACCESS_DENIED ? "another program holds Argo\xE2\x80\x99s connection" : "Windows error " + std::to_string(error);
  }
  auto server = std::make_shared<Server>(name, std::move(handlers));
  {
    std::lock_guard<std::mutex> hold(g_lock);
    g_server = server;
  }
  std::thread(Listen, server, first).detach();
  return {};
}

// static
void AgentPipe::Stop() {
  std::lock_guard<std::mutex> hold(g_lock);
  if (g_server) SetEvent(g_server->stop.get());
  g_server = nullptr;
  for (auto& [id, client] : g_clients) SetEvent(client->gone.get());
}

// static
void AgentPipe::Send(long long id, const std::string& line) {
  std::shared_ptr<Client> client;
  {
    std::lock_guard<std::mutex> hold(g_lock);
    if (const auto found = g_clients.find(id); found != g_clients.end()) client = found->second;
  }
  if (!client) return;
  std::lock_guard<std::mutex> hold(client->lock);
  if (client->closing) return;
  client->lines.push_back(line + "\n");
  client->waiting += line.size() + 1;
  if (client->waiting > kMostWaiting) SetEvent(client->gone.get());
  client->more.notify_all();
}

// static
void AgentPipe::Close(long long id) {
  std::shared_ptr<Client> client;
  {
    std::lock_guard<std::mutex> hold(g_lock);
    if (const auto found = g_clients.find(id); found != g_clients.end()) client = found->second;
  }
  if (!client) return;
  // What was said last still goes out.
  std::lock_guard<std::mutex> hold(client->lock);
  client->closing = true;
  client->more.notify_all();
}

#else

std::string AgentPipe::Start(const std::string&, Handlers) { return "only on Windows"; }
void AgentPipe::Stop() {}
void AgentPipe::Send(long long, const std::string&) {}
void AgentPipe::Close(long long) {}

#endif

}  // namespace argo
