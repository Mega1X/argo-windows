// Tests for src/core/argocore: the shell's way to ArgoCore. Without a library they
// check the C++ stand-ins; with --require-library (and ARGO_CORE_LIBRARY naming
// ArgoCoreC) they check that ArgoCore loads and answers as the stand-ins do.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "core/address.h"
#include "core/argocore.h"

using namespace argo::core;

namespace {

int g_failures = 0;
int g_checks = 0;

void Check(bool ok, const std::string& what) {
  ++g_checks;
  if (!ok) {
    ++g_failures;
    std::fprintf(stderr, "failed: %s\n", what.c_str());
  }
}

}  // namespace

int main(int argc, char* argv[]) {
  const bool require = argc > 1 && std::strcmp(argv[1], "--require-library") == 0;
  const char* library = std::getenv("ARGO_CORE_LIBRARY");
  const std::filesystem::path data = std::filesystem::temp_directory_path() / "argocore-tests-data";
  std::filesystem::remove_all(data);
  std::filesystem::create_directories(data);

  // A settings.json that picks DuckDuckGo, as the Mac app writes it.
  if (require) {
    std::FILE* f = std::fopen((data / "settings.json").string().c_str(), "wb");
    std::fputs("{\n  \"searchEngine\" : \"duckduckgo\"\n}", f);
    std::fclose(f);
  }

  LoadArgoCore(std::filesystem::path("."),
               library ? std::optional<std::string>(library) : std::nullopt, data);
  std::printf("%s\n", ArgoCoreStatus().c_str());
  Check(ArgoCoreLoaded() == require, "loaded only when a library is required");

  const SearchEngine engine = require ? SearchEngine::kDuckDuckGo : SearchEngine::kGoogle;
  Check(SettingsSearchEngine() == engine, "the search engine comes from settings.json");

  // ArgoCore and the C++ stand-ins agree on what Enter opens.
  const std::vector<std::string> typed = {
      "example.com",  "  example.com/path?q=1  ", "https://example.com", "localhost:3000",
      "10.0.0.1",     "192.168.1.1:8080/admin",   "about:blank",         "3.14",
      "chapter-2.16", "how tall is everest",      "hello",               "c++ & rust",
      "a+b=c",        "   ",                      "sub.domain.co.uk:443"};
  for (const std::string& t : typed) {
    const std::string got = NavigationForTyped(t);
    const std::string expected = NavigationFor(t, engine);
    Check(got == expected, "'" + t + "' opens " + got + ", expected " + expected);
  }

  // Closing tabs: the one shown before, else the one above, else below, else none.
  Check(CloseSuccessorIndex(2, 0, 4) == std::optional<size_t>(0), "back to the tab shown before");
  Check(CloseSuccessorIndex(2, std::nullopt, 4) == std::optional<size_t>(1), "the tab above");
  Check(CloseSuccessorIndex(0, std::nullopt, 4) == std::optional<size_t>(1), "the tab below");
  Check(CloseSuccessorIndex(2, 2, 4) == std::optional<size_t>(1), "not the closing tab itself");
  Check(!CloseSuccessorIndex(0, std::nullopt, 1), "the last tab hands over to nothing");

  // Copying a link drops its trackers only when ArgoCore is there to say which.
  const std::string link = "https://example.com/a?utm_source=x&id=4#top";
  Check(CleanUrl(link) == (require ? "https://example.com/a?id=4#top" : link), "copied links");

  std::filesystem::remove_all(data);
  std::printf("%d checks, %d failed\n", g_checks, g_failures);
  return g_failures == 0 ? 0 : 1;
}
