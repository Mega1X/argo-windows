#include "shell/library.h"

#include <chrono>
#include <filesystem>
#include <system_error>

#include "core/profile.h"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <knownfolders.h>
#include <objbase.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <wincodec.h>
#include <wrl/client.h>
#endif

namespace argo {
namespace {

#if defined(_WIN32)
std::filesystem::path KnownFolder(const KNOWNFOLDERID& id) {
  std::filesystem::path folder;
  PWSTR known = nullptr;
  if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &known)) && known) folder = known;
  CoTaskMemFree(known);
  return folder;
}
#endif

std::filesystem::path FolderFor(const std::string& id) {
#if defined(_WIN32)
  if (id == "documents") return KnownFolder(FOLDERID_Documents);
  if (id == "desktop") return KnownFolder(FOLDERID_Desktop);
  if (id == "screenshots") return KnownFolder(FOLDERID_Screenshots);
  if (id == "downloads") return KnownFolder(FOLDERID_Downloads);
  return {};
#else
  const char* home = std::getenv("HOME");
  if (!home) return {};
  if (id == "documents") return std::filesystem::path(home) / "Documents";
  if (id == "desktop") return std::filesystem::path(home) / "Desktop";
  if (id == "screenshots") return std::filesystem::path(home) / "Pictures" / "Screenshots";
  if (id == "downloads") return std::filesystem::path(home) / "Downloads";
  return {};
#endif
}

void AddFiles(const std::filesystem::path& folder, std::vector<core::MediaFile>& files) {
  std::error_code error;
  if (folder.empty() || !std::filesystem::is_directory(folder, error)) return;
  // The folder's own files, as the Mac's Library reads them: not what's in the folders inside.
  for (std::filesystem::directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
    std::error_code file_error;
    if (!it->is_regular_file(file_error)) continue;
    const auto changed = it->last_write_time(file_error);
    if (file_error) continue;
    const auto system = std::chrono::clock_cast<std::chrono::system_clock>(changed);
    const long long seconds =
        std::chrono::duration_cast<std::chrono::seconds>(system.time_since_epoch()).count();
    files.push_back({core::PathToUtf8(it->path()), seconds, false});
    if (files.size() > 20000) return;  // a folder that big: enough to pick the newest from
  }
}

#if defined(_WIN32)
std::string Base64(const unsigned char* data, size_t size) {
  static constexpr char kDigits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string out;
  out.reserve((size + 2) / 3 * 4);
  for (size_t i = 0; i < size; i += 3) {
    const unsigned v = (data[i] << 16) | (i + 1 < size ? data[i + 1] << 8 : 0) | (i + 2 < size ? data[i + 2] : 0);
    out += kDigits[(v >> 18) & 63];
    out += kDigits[(v >> 12) & 63];
    out += i + 1 < size ? kDigits[(v >> 6) & 63] : '=';
    out += i + 2 < size ? kDigits[v & 63] : '=';
  }
  return out;
}
#endif

}  // namespace

std::vector<core::MediaFile> MediaFolderFiles(const std::vector<std::string>& folders, const std::string& test_folder) {
  std::vector<core::MediaFile> files;
  if (!test_folder.empty()) {
    AddFiles(core::PathFromUtf8(test_folder), files);
    return files;
  }
  for (const std::string& id : folders) AddFiles(FolderFor(id), files);
  return files;
}

std::string MediaThumbnail(const std::string& path, int size) {
#if defined(_WIN32)
  using Microsoft::WRL::ComPtr;
  const HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  std::string url;
  {
    ComPtr<IShellItemImageFactory> factory;
    HBITMAP bitmap = nullptr;
    // Windows' own small copy, as File Explorer shows it; none is made for a file it can't draw.
    if (SUCCEEDED(SHCreateItemFromParsingName(core::PathFromUtf8(path).wstring().c_str(), nullptr,
                                              IID_PPV_ARGS(&factory))) &&
        SUCCEEDED(factory->GetImage(SIZE{size, size}, SIIGBF_THUMBNAILONLY | SIIGBF_BIGGERSIZEOK, &bitmap))) {
      ComPtr<IWICImagingFactory> wic;
      ComPtr<IWICBitmap> source;
      ComPtr<IStream> stream;
      ComPtr<IWICBitmapEncoder> encoder;
      ComPtr<IWICBitmapFrameEncode> frame;
      if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic))) &&
          SUCCEEDED(wic->CreateBitmapFromHBITMAP(bitmap, nullptr, WICBitmapUsePremultipliedAlpha, &source)) &&
          SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) &&
          SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) &&
          SUCCEEDED(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache)) &&
          SUCCEEDED(encoder->CreateNewFrame(&frame, nullptr)) && SUCCEEDED(frame->Initialize(nullptr)) &&
          SUCCEEDED(frame->WriteSource(source.Get(), nullptr)) && SUCCEEDED(frame->Commit()) &&
          SUCCEEDED(encoder->Commit())) {
        HGLOBAL memory = nullptr;
        if (SUCCEEDED(GetHGlobalFromStream(stream.Get(), &memory)) && memory) {
          const SIZE_T bytes = GlobalSize(memory);
          if (const void* data = GlobalLock(memory)) {
            url = "data:image/png;base64," + Base64(static_cast<const unsigned char*>(data), bytes);
            GlobalUnlock(memory);
          }
        }
      }
      DeleteObject(bitmap);
    }
  }
  if (SUCCEEDED(init)) CoUninitialize();
  return url;
#else
  (void)path;
  (void)size;
  return std::string();
#endif
}

}  // namespace argo
