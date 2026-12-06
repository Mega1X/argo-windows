#include "shell/clipboard.h"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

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

}  // namespace argo
