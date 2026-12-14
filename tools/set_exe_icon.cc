// Puts Argo's icon on argo.exe after the build.
//
// argo.exe is CEF's bootstrap.exe, copied (CMakeLists.txt), so it carries bootstrap's own icon and no resource
// file of Argo's can reach it at link time. This takes out every icon the program holds and writes in the images
// of an .ico file, as icon group 1, which File Explorer, the taskbar and the Start menu show.
//
// set_exe_icon <program.exe> <icon.ico>

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace {

// RT_ICON and RT_GROUP_ICON as wide names, whether or not the build defines UNICODE.
const LPCWSTR kIcon = MAKEINTRESOURCEW(3);
const LPCWSTR kGroupIcon = MAKEINTRESOURCEW(14);

#pragma pack(push, 1)
struct IconDirEntry {  // One image in an .ico file.
  BYTE width, height, colors, reserved;
  WORD planes, bit_count;
  DWORD bytes, offset;
};
struct GroupIconEntry {  // The same image in a program's icon group: its resource id instead of its offset.
  BYTE width, height, colors, reserved;
  WORD planes, bit_count;
  DWORD bytes;
  WORD id;
};
struct IconDir {
  WORD reserved, type, count;
};
#pragma pack(pop)

struct Resource {
  LPCWSTR type;
  std::wstring name;  // "#<id>" for a numbered one.
  WORD id = 0;
  bool numbered = false;
  WORD language = 0;
};

struct Found {
  std::vector<Resource> list;
  Resource current;  // The one whose languages are being listed.
};

BOOL CALLBACK OnLanguage(HMODULE, LPCWSTR, LPCWSTR, WORD language, LONG_PTR context) {
  auto* found = reinterpret_cast<Found*>(context);
  Resource resource = found->current;
  resource.language = language;
  found->list.push_back(resource);
  return TRUE;
}

BOOL CALLBACK OnName(HMODULE module, LPCWSTR type, LPWSTR name, LONG_PTR context) {
  auto* found = reinterpret_cast<Found*>(context);
  Resource resource;
  resource.type = type;
  if (IS_INTRESOURCE(name)) {
    resource.numbered = true;
    resource.id = static_cast<WORD>(reinterpret_cast<ULONG_PTR>(name));
  } else {
    resource.name = name;
  }
  found->current = resource;
  EnumResourceLanguagesW(module, type, name, OnLanguage, context);
  return TRUE;
}

// Every icon and icon group in the program, in each of its languages.
std::vector<Resource> Icons(const std::wstring& program) {
  Found found;
  HMODULE module = LoadLibraryExW(program.c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
  if (module == nullptr) return {};
  EnumResourceNamesW(module, kGroupIcon, OnName, reinterpret_cast<LONG_PTR>(&found));
  EnumResourceNamesW(module, kIcon, OnName, reinterpret_cast<LONG_PTR>(&found));
  FreeLibrary(module);
  return found.list;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
  if (argc != 3) {
    std::fprintf(stderr, "set_exe_icon <program.exe> <icon.ico>\n");
    return 2;
  }
  const std::wstring program = argv[1];
  std::ifstream file(argv[2], std::ios::binary);
  std::vector<BYTE> ico((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  if (ico.size() < sizeof(IconDir)) {
    std::fprintf(stderr, "set_exe_icon: can't read the icon\n");
    return 1;
  }
  IconDir dir;
  std::memcpy(&dir, ico.data(), sizeof(dir));
  if (dir.type != 1 || dir.count == 0 || ico.size() < sizeof(IconDir) + dir.count * sizeof(IconDirEntry)) {
    std::fprintf(stderr, "set_exe_icon: not an icon file\n");
    return 1;
  }

  const std::vector<Resource> old = Icons(program);
  HANDLE update = BeginUpdateResourceW(program.c_str(), FALSE);
  if (update == nullptr) {
    std::fprintf(stderr, "set_exe_icon: can't open the program (%lu)\n", GetLastError());
    return 1;
  }
  for (const Resource& resource : old) {
    LPCWSTR name = resource.numbered ? MAKEINTRESOURCEW(resource.id) : resource.name.c_str();
    UpdateResourceW(update, resource.type, name, resource.language, nullptr, 0);
  }

  const WORD language = MAKELANGID(LANG_NEUTRAL, SUBLANG_NEUTRAL);
  std::vector<BYTE> group(sizeof(IconDir) + dir.count * sizeof(GroupIconEntry));
  std::memcpy(group.data(), &dir, sizeof(dir));
  for (WORD index = 0; index < dir.count; ++index) {
    IconDirEntry entry;
    std::memcpy(&entry, ico.data() + sizeof(IconDir) + index * sizeof(IconDirEntry), sizeof(entry));
    if (static_cast<uint64_t>(entry.offset) + entry.bytes > ico.size()) {
      EndUpdateResourceW(update, TRUE);
      std::fprintf(stderr, "set_exe_icon: the icon file is cut short\n");
      return 1;
    }
    const WORD id = static_cast<WORD>(index + 1);
    if (!UpdateResourceW(update, kIcon, MAKEINTRESOURCEW(id), language, ico.data() + entry.offset,
                         entry.bytes)) {
      EndUpdateResourceW(update, TRUE);
      std::fprintf(stderr, "set_exe_icon: can't write image %u (%lu)\n", id, GetLastError());
      return 1;
    }
    GroupIconEntry grouped{entry.width, entry.height, entry.colors, entry.reserved,
                           entry.planes, entry.bit_count, entry.bytes, id};
    std::memcpy(group.data() + sizeof(IconDir) + index * sizeof(GroupIconEntry), &grouped, sizeof(grouped));
  }
  if (!UpdateResourceW(update, kGroupIcon, MAKEINTRESOURCEW(1), language, group.data(),
                       static_cast<DWORD>(group.size()))) {
    EndUpdateResourceW(update, TRUE);
    std::fprintf(stderr, "set_exe_icon: can't write the icon group (%lu)\n", GetLastError());
    return 1;
  }
  if (!EndUpdateResourceW(update, FALSE)) {
    std::fprintf(stderr, "set_exe_icon: can't save the program (%lu)\n", GetLastError());
    return 1;
  }
  std::printf("set_exe_icon: %u images\n", dir.count);
  return 0;
}
