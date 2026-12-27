#include "shell/clipboard.h"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include <cstring>
#include <utility>

namespace argo {

bool CopyToClipboard(const std::string& text) {
#if defined(_WIN32)
  const int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
  if (length <= 0 || !OpenClipboard(nullptr)) return false;
  EmptyClipboard();
  bool copied = false;
  if (HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, static_cast<SIZE_T>(length) * sizeof(wchar_t))) {
    if (void* wide = GlobalLock(memory)) {
      MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, static_cast<wchar_t*>(wide), length);
      GlobalUnlock(memory);
      copied = SetClipboardData(CF_UNICODETEXT, memory) != nullptr;
    }
    if (!copied) GlobalFree(memory);  // the clipboard owns it once set
  }
  CloseClipboard();
  return copied;
#else
  (void)text;
  return false;
#endif
}

bool CopyImageToClipboard(const std::vector<unsigned char>& png, const std::vector<std::uint8_t>& dib) {
#if defined(_WIN32)
  if ((png.empty() && dib.empty()) || !OpenClipboard(nullptr)) return false;
  EmptyClipboard();
  auto put = [](UINT format, const void* bytes, size_t size) {
    if (!format || !size) return false;
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, size);
    if (!memory) return false;
    bool set = false;
    if (void* to = GlobalLock(memory)) {
      memcpy(to, bytes, size);
      GlobalUnlock(memory);
      set = SetClipboardData(format, memory) != nullptr;
    }
    if (!set) GlobalFree(memory);  // the clipboard owns it once set
    return set;
  };
  const bool png_set = put(RegisterClipboardFormatW(L"PNG"), png.data(), png.size());
  const bool dib_set = put(CF_DIB, dib.data(), dib.size());
  CloseClipboard();
  return png_set || dib_set;
#else
  (void)png;
  (void)dib;
  return false;
#endif
}

std::optional<std::string> ClipboardText() {
#if defined(_WIN32)
  if (!IsClipboardFormatAvailable(CF_UNICODETEXT) || !OpenClipboard(nullptr)) return std::nullopt;
  std::optional<std::string> text;
  if (HANDLE memory = GetClipboardData(CF_UNICODETEXT)) {
    if (const auto* wide = static_cast<const wchar_t*>(GlobalLock(memory))) {
      const int length = WideCharToMultiByte(CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr);
      if (length > 0) {
        std::string utf8(static_cast<size_t>(length), '\0');
        WideCharToMultiByte(CP_UTF8, 0, wide, -1, utf8.data(), length, nullptr, nullptr);
        utf8.resize(static_cast<size_t>(length) - 1);  // without the closing zero
        text = std::move(utf8);
      }
      GlobalUnlock(memory);
    }
  }
  CloseClipboard();
  return text;
#else
  return std::nullopt;
#endif
}

bool AltGrDown() {
#if defined(_WIN32)
  return (GetKeyState(VK_RMENU) & 0x8000) != 0;
#else
  return false;
#endif
}

bool KeyHeld(int vk) {
#if defined(_WIN32)
  return (GetAsyncKeyState(vk) & 0x8000) != 0;
#else
  (void)vk;
  return false;
#endif
}

bool KeyPressed(int vk) {
#if defined(_WIN32)
  // The high bit is the key now, the low bit a press since the last call.
  return (GetAsyncKeyState(vk) & 0x8001) != 0;
#else
  (void)vk;
  return false;
#endif
}

void AlertSound() {
#if defined(_WIN32)
  MessageBeep(MB_OK);
#endif
}

}  // namespace argo
