#include "core/argocore.h"

#include <cstddef>
#include <fstream>
#include <iterator>
#include <mutex>
#include <sstream>
#include <vector>

#include "core/profile.h"
#include "core/tabs.h"

#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace argo::core {
namespace {

// The functions of include/argo_core.h this file uses.
struct Api {
  int (*abi)() = nullptr;
  void (*free_string)(char*) = nullptr;
  char* (*upstream)() = nullptr;
  char* (*navigation_for)(const char*, const char*) = nullptr;
  std::ptrdiff_t (*close_successor)(std::ptrdiff_t, std::ptrdiff_t, std::ptrdiff_t) = nullptr;
  char* (*clean_url)(const char*) = nullptr;
  char* (*settings_search_engine)(const char*) = nullptr;
};

constexpr int kAbi = 1;

struct State {
  std::once_flag once;
  bool loaded = false;
  Api api;
  std::string status = "ArgoCore not loaded: LoadArgoCore was not called";
  SearchEngine engine = SearchEngine::kGoogle;
  std::string engine_name = "google";
};

State& Shared() {
  static State state;
  return state;
}

void* OpenLibrary(const std::filesystem::path& path, std::string* error) {
#if defined(_WIN32)
  // Its own folder first, so the Swift runtime DLLs beside it are the ones found.
  HMODULE module = LoadLibraryExW(path.wstring().c_str(), nullptr,
                                  LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
  if (!module) *error = "Windows error " + std::to_string(GetLastError());
  return reinterpret_cast<void*>(module);
#else
  void* handle = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
  if (!handle) {
    const char* message = dlerror();
    *error = message ? message : "dlopen failed";
  }
  return handle;
#endif
}

void* Find(void* library, const char* name) {
#if defined(_WIN32)
  return reinterpret_cast<void*>(GetProcAddress(reinterpret_cast<HMODULE>(library), name));
#else
  return dlsym(library, name);
#endif
}

template <typename F>
bool Bind(void* library, const char* name, F* slot) {
  *slot = reinterpret_cast<F>(Find(library, name));
  return *slot != nullptr;
}

// A string the library returned, copied and handed back to it.
std::string Take(const Api& api, char* s) {
  if (!s) return {};
  std::string out(s);
  api.free_string(s);
  return out;
}

SearchEngine EngineNamed(const std::string& name) {
  if (name == "duckduckgo") return SearchEngine::kDuckDuckGo;
  if (name == "bing") return SearchEngine::kBing;
  if (name == "kagi") return SearchEngine::kKagi;
  return SearchEngine::kGoogle;
}

std::optional<std::string> ReadFile(const std::filesystem::path& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return std::nullopt;
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

void Load(State& state, const std::filesystem::path& folder,
          const std::optional<std::string>& override_path, const std::filesystem::path& data_dir) {
  const std::filesystem::path path = override_path && !override_path->empty()
                                         ? PathFromUtf8(*override_path)
                                         : folder / ArgoCoreLibraryName();
  std::string error;
  void* library = OpenLibrary(path, &error);
  if (!library) {
    state.status = "ArgoCore not loaded from " + PathToUtf8(path) + ": " + error;
    return;
  }
  Api api;
  const bool found = Bind(library, "argo_core_abi", &api.abi) &&
                     Bind(library, "argo_core_free", &api.free_string) &&
                     Bind(library, "argo_core_upstream", &api.upstream) &&
                     Bind(library, "argo_core_navigation_for", &api.navigation_for) &&
                     Bind(library, "argo_core_close_successor", &api.close_successor) &&
                     Bind(library, "argo_core_clean_url", &api.clean_url) &&
                     Bind(library, "argo_core_settings_search_engine", &api.settings_search_engine);
  if (!found) {
    state.status = "ArgoCore not loaded from " + PathToUtf8(path) + ": a function is missing";
    return;
  }
  if (api.abi() != kAbi) {
    state.status = "ArgoCore not loaded from " + PathToUtf8(path) + ": ABI " +
                   std::to_string(api.abi()) + ", expected " + std::to_string(kAbi);
    return;
  }
  // The library stays loaded for the life of the process.
  state.api = api;
  state.loaded = true;
  const std::optional<std::string> settings = ReadFile(data_dir / "settings.json");
  state.engine_name = Take(api, api.settings_search_engine(settings ? settings->c_str() : nullptr));
  state.engine = EngineNamed(state.engine_name);
  state.status = "ArgoCore " + Take(api, api.upstream()) + " (ABI " + std::to_string(kAbi) +
                 "), search engine " + state.engine_name;
}

}  // namespace

const char* ArgoCoreLibraryName() {
#if defined(_WIN32)
  return "ArgoCoreC.dll";
#else
  return "libArgoCoreC.so";
#endif
}

void LoadArgoCore(const std::filesystem::path& folder,
                  const std::optional<std::string>& override_path,
                  const std::filesystem::path& data_dir) {
  State& state = Shared();
  std::call_once(state.once, [&] { Load(state, folder, override_path, data_dir); });
}

bool ArgoCoreLoaded() { return Shared().loaded; }

std::string ArgoCoreStatus() { return Shared().status; }

SearchEngine SettingsSearchEngine() { return Shared().engine; }

std::string NavigationForTyped(std::string_view typed) {
  const State& state = Shared();
  if (!state.loaded) return NavigationFor(typed, state.engine);
  const std::string text(typed);
  return Take(state.api, state.api.navigation_for(text.c_str(), state.engine_name.c_str()));
}

std::optional<size_t> CloseSuccessorIndex(size_t closing, std::optional<size_t> previous,
                                          size_t count) {
  const State& state = Shared();
  if (!state.loaded) {
    std::vector<size_t> list;
    for (size_t i = 0; i < count; ++i) list.push_back(i);
    return CloseSuccessor<size_t>(closing, previous, list);
  }
  const std::ptrdiff_t next = state.api.close_successor(
      static_cast<std::ptrdiff_t>(closing),
      previous ? static_cast<std::ptrdiff_t>(*previous) : -1, static_cast<std::ptrdiff_t>(count));
  if (next < 0) return std::nullopt;
  return static_cast<size_t>(next);
}

std::string CleanUrl(std::string_view url) {
  const State& state = Shared();
  if (!state.loaded) return std::string(url);
  const std::string text(url);
  return Take(state.api, state.api.clean_url(text.c_str()));
}

}  // namespace argo::core
