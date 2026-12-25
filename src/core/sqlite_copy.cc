#include "core/sqlite_copy.h"

#include <random>
#include <system_error>
#include <type_traits>

#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace argo::core {
namespace {

// The few functions used, as sqlite3.h declares them.
#if defined(_WIN32)
#define ARGO_SQLITE_CALL __stdcall
#else
#define ARGO_SQLITE_CALL
#endif
struct Sqlite {
  int(ARGO_SQLITE_CALL* open)(const char*, void**, int, const char*) = nullptr;
  int(ARGO_SQLITE_CALL* close)(void*) = nullptr;
  int(ARGO_SQLITE_CALL* prepare)(void*, const char*, int, void**, const char**) = nullptr;
  int(ARGO_SQLITE_CALL* step)(void*) = nullptr;
  int(ARGO_SQLITE_CALL* columns)(void*) = nullptr;
  const unsigned char*(ARGO_SQLITE_CALL* text)(void*, int) = nullptr;
  int(ARGO_SQLITE_CALL* finalize)(void*) = nullptr;
  bool ready = false;
};
constexpr int kOpenReadWrite = 2;  // its write-ahead log goes into the copy
constexpr int kRow = 100;

const Sqlite& Library() {
  static const Sqlite library = [] {
    Sqlite s;
#if defined(_WIN32)
    const HMODULE module = LoadLibraryExW(L"winsqlite3.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    const auto find = [&](auto& to, const char* name) {
      to = module ? reinterpret_cast<std::decay_t<decltype(to)>>(reinterpret_cast<void*>(GetProcAddress(module, name))) : nullptr;
      return to != nullptr;
    };
#else
    void* const module = dlopen("libsqlite3.so.0", RTLD_NOW | RTLD_LOCAL);
    const auto find = [&](auto& to, const char* name) {
      to = module ? reinterpret_cast<std::decay_t<decltype(to)>>(dlsym(module, name)) : nullptr;
      return to != nullptr;
    };
#endif
    s.ready = find(s.open, "sqlite3_open_v2") && find(s.close, "sqlite3_close") && find(s.prepare, "sqlite3_prepare_v2") &&
              find(s.step, "sqlite3_step") && find(s.columns, "sqlite3_column_count") && find(s.text, "sqlite3_column_text") &&
              find(s.finalize, "sqlite3_finalize");
    return s;
  }();
  return library;
}

std::string Rows(const std::filesystem::path& file, const char* sql) {
  const Sqlite& sqlite = Library();
  const std::u8string path = file.u8string();
  void* database = nullptr;
  std::string out;
  if (sqlite.open(reinterpret_cast<const char*>(path.c_str()), &database, kOpenReadWrite, nullptr) == 0) {
    void* statement = nullptr;
    if (sqlite.prepare(database, sql, -1, &statement, nullptr) == 0) {
      while (sqlite.step(statement) == kRow) {
        if (!out.empty()) out += '\x1E';
        for (int i = 0; i < sqlite.columns(statement); ++i) {
          if (i) out += '\x1F';
          const unsigned char* text = sqlite.text(statement, i);
          for (; text && *text; ++text) {
            if (*text != 0x1E && *text != 0x1F) out += static_cast<char>(*text);
          }
        }
      }
    }
    sqlite.finalize(statement);
  }
  sqlite.close(database);
  return out;
}

}  // namespace

std::string QueryCopy(const std::filesystem::path& database, const char* sql) {
  std::error_code error;
  if (!Library().ready || !std::filesystem::is_regular_file(database, error)) return {};
  std::random_device random;
  const std::filesystem::path folder = std::filesystem::temp_directory_path(error) /
                                       ("argo-import-" + std::to_string(random()) + "-" + std::to_string(random()));
  if (error || !std::filesystem::create_directory(folder, error)) return {};
  // The log of what isn't in the file yet comes too. Its index (-shm) stays: SQLite makes it again.
  const std::filesystem::path copy = folder / "copy.sqlite";
  std::string rows;
  if (std::filesystem::copy_file(database, copy, error)) {
    for (const char* suffix : {"-wal", "-journal"}) {
      std::filesystem::path from = database;
      std::filesystem::path to = copy;
      from += suffix;
      to += suffix;
      std::error_code missing;
      std::filesystem::copy_file(from, to, missing);
    }
    rows = Rows(copy, sql);
  }
  std::filesystem::remove_all(folder, error);
  return rows;
}

}  // namespace argo::core
