#include "shell/tab_icon.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>

#include "core/argocore.h"
#include "core/profile.h"
#include "include/cef_parser.h"
#include "include/wrapper/cef_helpers.h"
#include "shell/tab_icon_pixels.h"

namespace argo {
namespace {

constexpr int kShown = 32;  // 16 points at two pixels each
constexpr int kKept = 256;  // the Mac's custom icon file
constexpr size_t kLargestFile = 2 * 1024 * 1024;

struct TabIcon {
  CefRefPtr<CefImage> image;
  std::vector<std::uint8_t> pixels;  // as shown
};

std::map<std::string, TabIcon>& Icons() {
  static std::map<std::string, TabIcon> icons;
  return icons;
}

// Where `key`'s picture is kept; empty for a key that isn't a custom icon's.
std::filesystem::path FileOf(const std::string& key) {
  const std::string file = core::TabIconFile(key);
  return file.empty() ? std::filesystem::path() : core::DataFolder() / "Favicons" / core::PathFromUtf8(file);
}

CefRefPtr<CefImage> Image(const std::vector<std::uint8_t>& pixels, int side, float scale) {
  if (pixels.empty()) return nullptr;
  CefRefPtr<CefImage> image = CefImage::CreateImage();
  return image->AddBitmap(scale, side, side, CEF_COLOR_TYPE_BGRA_8888, CEF_ALPHA_TYPE_PREMULTIPLIED, pixels.data(),
                          pixels.size())
             ? image
             : nullptr;
}

}  // namespace

CefRefPtr<CefImage> KeptTabIcon(const std::string& key) {
  CEF_REQUIRE_UI_THREAD();
  if (key.empty()) return nullptr;
  if (const auto it = Icons().find(key); it != Icons().end()) return it->second.image;
  TabIcon& icon = Icons()[key];  // none is kept too: the disk is asked once
  const std::filesystem::path path = FileOf(key);
  std::error_code error;
  if (path.empty()) return nullptr;
  const auto size = std::filesystem::file_size(path, error);
  if (error || size > kLargestFile) return nullptr;
  std::ifstream in(path, std::ios::binary);
  const std::string file((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  icon.pixels = PicturePixels(file, kShown);
  icon.image = Image(icon.pixels, kShown, 2.0f);
  return icon.image;
}

bool MakeTabIcon(const std::string& key, const std::string& emoji, const std::string& picture, bool keep) {
  CEF_REQUIRE_UI_THREAD();
  const std::filesystem::path path = FileOf(key);
  if (path.empty()) return false;
  auto draw = [&](int side) { return emoji.empty() ? PicturePixels(picture, side) : EmojiPixels(emoji, side); };
  TabIcon icon;
  icon.pixels = draw(kShown);
  icon.image = Image(icon.pixels, kShown, 2.0f);
  if (!icon.image) return false;
  if (keep) {
    CefRefPtr<CefImage> large = Image(draw(kKept), kKept, 1.0f);
    int width = 0, height = 0;
    CefRefPtr<CefBinaryValue> data = large ? large->GetAsPNG(1.0f, true, width, height) : nullptr;
    if (!data || data->GetSize() == 0) return false;
    std::vector<char> png(data->GetSize());
    data->GetData(png.data(), png.size(), 0);
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);
    std::ofstream out(path, std::ios::binary);
    out.write(png.data(), static_cast<std::streamsize>(png.size()));
    out.close();
    if (!out) return false;
  }
  Icons()[key] = icon;
  return true;
}

void RemoveTabIcon(const std::string& key) {
  CEF_REQUIRE_UI_THREAD();
  const std::filesystem::path path = FileOf(key);
  if (path.empty()) return;
  Icons().erase(key);
  std::error_code error;
  std::filesystem::remove(path, error);
}

std::string DescribeTabIcon(const std::string& key) {
  const auto it = Icons().find(key);
  if (it == Icons().end() || it->second.pixels.empty()) return "nothing drawn";
  const std::vector<std::uint8_t>& pixels = it->second.pixels;
  int covered = 0, colored = 0;
  for (size_t i = 0; i + 3 < pixels.size(); i += 4) {
    if (pixels[i + 3] < 128) continue;
    ++covered;
    const int off = pixels[i + 2] - pixels[i];  // red over blue: Ink has less red than blue
    if (off > 40 || off < -40) ++colored;
  }
  return std::string(colored * 4 > covered && covered ? "in color, " : "plain, ") + std::to_string(covered) + " of " +
         std::to_string(pixels.size() / 4) + " pixels";
}

std::string IconData(CefRefPtr<CefImage> icon) {
  if (!icon || icon->IsEmpty()) return std::string();
  int width = 0, height = 0;
  CefRefPtr<CefBinaryValue> png = icon->GetAsPNG(2.0f, true, width, height);
  if (!png || !png->GetSize()) return std::string();
  std::vector<unsigned char> bytes(png->GetSize());
  png->GetData(bytes.data(), bytes.size(), 0);
  return "data:image/png;base64," + CefBase64Encode(bytes.data(), bytes.size()).ToString();
}

}  // namespace argo
