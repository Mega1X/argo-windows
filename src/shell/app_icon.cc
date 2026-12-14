#include "shell/app_icon.h"

#include <fstream>
#include <iterator>
#include <vector>

#include "include/cef_image.h"
#include "shell/files.h"

namespace argo {

namespace {

CefRefPtr<CefImage> LoadIcon() {
  const std::filesystem::path program = ProgramFile();
  if (program.empty()) return nullptr;
  std::ifstream file(program.parent_path() / "argo.png", std::ios::binary);
  const std::vector<char> png((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  if (png.empty()) return nullptr;
  CefRefPtr<CefImage> image = CefImage::CreateImage();
  if (!image->AddPNG(1.0f, png.data(), png.size())) return nullptr;
  return image;
}

}  // namespace

void SetArgoIcon(CefRefPtr<CefWindow> window) {
  static CefRefPtr<CefImage> icon = LoadIcon();
  if (!icon || !window) return;
  window->SetWindowIcon(icon);
  window->SetWindowAppIcon(icon);
}

}  // namespace argo
