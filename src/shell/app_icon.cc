#include "shell/app_icon.h"

#include <fstream>
#include <iterator>
#include <vector>

#include "include/cef_image.h"
#include "shell/files.h"

namespace argo {

namespace {

// `scale`: how many of the picture's pixels make a point.
CefRefPtr<CefImage> LoadIcon(float scale) {
  const std::filesystem::path program = ProgramFile();
  if (program.empty()) return nullptr;
  std::ifstream file(program.parent_path() / "argo.png", std::ios::binary);
  const std::vector<char> png((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  if (png.empty()) return nullptr;
  CefRefPtr<CefImage> image = CefImage::CreateImage();
  if (!image->AddPNG(scale, png.data(), png.size())) return nullptr;
  return image;
}

}  // namespace

void SetArgoIcon(CefRefPtr<CefWindow> window) {
  static CefRefPtr<CefImage> icon = LoadIcon(1.0f);
  if (!icon || !window) return;
  window->SetWindowIcon(icon);
  window->SetWindowAppIcon(icon);
}

CefRefPtr<CefImage> ArgoPicture() {
  static CefRefPtr<CefImage> picture = LoadIcon(4.0f);  // argo.png is 256 pixels wide
  return picture;
}

}  // namespace argo
