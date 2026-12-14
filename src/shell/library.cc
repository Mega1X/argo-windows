#include "shell/library.h"

#include <chrono>
#include <cstring>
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
#include <oleidl.h>
#include <shlobj.h>
#include <shlwapi.h>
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

// `source` as PNG bytes; empty where it couldn't be made.
std::vector<unsigned char> EncodePng(IWICImagingFactory* wic, IWICBitmapSource* source) {
  using Microsoft::WRL::ComPtr;
  std::vector<unsigned char> png;
  ComPtr<IStream> stream;
  ComPtr<IWICBitmapEncoder> encoder;
  ComPtr<IWICBitmapFrameEncode> frame;
  if (SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) &&
      SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) &&
      SUCCEEDED(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache)) &&
      SUCCEEDED(encoder->CreateNewFrame(&frame, nullptr)) && SUCCEEDED(frame->Initialize(nullptr)) &&
      SUCCEEDED(frame->WriteSource(source, nullptr)) && SUCCEEDED(frame->Commit()) && SUCCEEDED(encoder->Commit())) {
    HGLOBAL memory = nullptr;
    if (SUCCEEDED(GetHGlobalFromStream(stream.Get(), &memory)) && memory) {
      const SIZE_T bytes = GlobalSize(memory);
      if (const void* data = GlobalLock(memory)) {
        const auto* first = static_cast<const unsigned char*>(data);
        png.assign(first, first + bytes);
        GlobalUnlock(memory);
      }
    }
  }
  return png;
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
      if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic))) &&
          SUCCEEDED(wic->CreateBitmapFromHBITMAP(bitmap, nullptr, WICBitmapUsePremultipliedAlpha, &source))) {
        const std::vector<unsigned char> png = EncodePng(wic.Get(), source.Get());
        if (!png.empty()) url = "data:image/png;base64," + Base64(png.data(), png.size());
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

std::string MediaAppName(const std::string& path) {
#if defined(_WIN32)
  const std::wstring extension = core::PathFromUtf8(path).extension().wstring();
  if (extension.empty()) return std::string();
  wchar_t name[256] = {};
  DWORD length = 256;
  if (FAILED(AssocQueryStringW(ASSOCF_INIT_IGNOREUNKNOWN, ASSOCSTR_FRIENDLYAPPNAME, extension.c_str(), nullptr, name,
                               &length))) {
    return std::string();
  }
  return core::PathToUtf8(std::filesystem::path(name));
#else
  (void)path;
  return std::string();
#endif
}

bool CopyMediaToClipboard(const std::string& path, bool picture, bool* picture_copied) {
#if defined(_WIN32)
  using Microsoft::WRL::ComPtr;
  const std::wstring wide = core::PathFromUtf8(path).wstring();
  // A picture also goes as itself (PNG, and a bitmap for apps that take only those), as the Mac's Copy Image puts
  // the image beside the file; a very big one goes as the file only.
  std::vector<unsigned char> png;
  std::vector<unsigned char> dib;
  if (picture) {
    const HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    {
      ComPtr<IWICImagingFactory> wic;
      ComPtr<IWICBitmapDecoder> decoder;
      ComPtr<IWICBitmapFrameDecode> frame;
      ComPtr<IWICFormatConverter> converter;
      UINT width = 0;
      UINT height = 0;
      if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic))) &&
          SUCCEEDED(wic->CreateDecoderFromFilename(wide.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand,
                                                   &decoder)) &&
          SUCCEEDED(decoder->GetFrame(0, &frame)) && SUCCEEDED(frame->GetSize(&width, &height)) && width && height &&
          static_cast<unsigned long long>(width) * height <= 50'000'000ULL &&
          SUCCEEDED(wic->CreateFormatConverter(&converter)) &&
          SUCCEEDED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr,
                                          0.0, WICBitmapPaletteTypeCustom))) {
        png = EncodePng(wic.Get(), converter.Get());
        // CF_DIB: a header, then the rows from the bottom up.
        const size_t stride = static_cast<size_t>(width) * 4;
        std::vector<unsigned char> pixels(stride * height);
        if (SUCCEEDED(converter->CopyPixels(nullptr, static_cast<UINT>(stride), static_cast<UINT>(pixels.size()),
                                            pixels.data()))) {
          BITMAPINFOHEADER header = {};
          header.biSize = sizeof(header);
          header.biWidth = static_cast<LONG>(width);
          header.biHeight = static_cast<LONG>(height);
          header.biPlanes = 1;
          header.biBitCount = 32;
          header.biCompression = BI_RGB;
          header.biSizeImage = static_cast<DWORD>(pixels.size());
          dib.resize(sizeof(header) + pixels.size());
          memcpy(dib.data(), &header, sizeof(header));
          for (UINT row = 0; row < height; ++row) {
            memcpy(dib.data() + sizeof(header) + static_cast<size_t>(row) * stride,
                   pixels.data() + static_cast<size_t>(height - 1 - row) * stride, stride);
          }
        }
      }
    }
    if (SUCCEEDED(init)) CoUninitialize();
  }
  if (!OpenClipboard(nullptr)) return false;
  EmptyClipboard();
  auto put = [](UINT format, const void* bytes, size_t size) {
    if (!format || !size) return false;
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, size);
    if (!memory) return false;
    bool set = false;
    if (void* to = GlobalLock(memory)) {
      if (bytes) memcpy(to, bytes, size);
      GlobalUnlock(memory);
      set = SetClipboardData(format, memory) != nullptr;
    }
    if (!set) GlobalFree(memory);  // the clipboard owns it once set
    return set;
  };
  // The file itself, as File Explorer's Copy gives it: DROPFILES, then the path and two closing zeros.
  std::vector<unsigned char> drop(sizeof(DROPFILES) + (wide.size() + 2) * sizeof(wchar_t), 0);
  DROPFILES files = {};
  files.pFiles = sizeof(DROPFILES);
  files.fWide = TRUE;
  memcpy(drop.data(), &files, sizeof(files));
  memcpy(drop.data() + sizeof(DROPFILES), wide.c_str(), wide.size() * sizeof(wchar_t));
  const bool copied = put(CF_HDROP, drop.data(), drop.size());
  const DWORD effect = DROPEFFECT_COPY;
  put(RegisterClipboardFormatW(L"Preferred DropEffect"), &effect, sizeof(effect));
  const bool png_set = put(RegisterClipboardFormatW(L"PNG"), png.data(), png.size());
  const bool dib_set = put(CF_DIB, dib.data(), dib.size());
  CloseClipboard();
  if (picture_copied) *picture_copied = png_set && dib_set;
  return copied;
#else
  (void)path;
  (void)picture;
  if (picture_copied) *picture_copied = false;
  return false;
#endif
}

}  // namespace argo
