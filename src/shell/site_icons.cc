#include "shell/site_icons.h"

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <utility>

#include "core/argocore.h"
#include "core/profile.h"
#include "include/wrapper/cef_helpers.h"

namespace argo {
namespace {

constexpr int kPoints = 16;
constexpr size_t kLargestFile = 512 * 1024;

std::map<std::string, CefRefPtr<CefImage>>& Icons() {
  static std::map<std::string, CefRefPtr<CefImage>> icons;
  return icons;
}

std::filesystem::path Folder() { return core::DataFolder() / "Favicons"; }

// A PNG shown 16 points wide whatever its pixels.
CefRefPtr<CefImage> Icon(const std::vector<unsigned char>& png) {
  if (png.size() < 24) return nullptr;
  const unsigned width = (png[16] << 24) | (png[17] << 16) | (png[18] << 8) | png[19];
  if (width == 0 || width > 1024) return nullptr;
  CefRefPtr<CefImage> image = CefImage::CreateImage();
  return image->AddPNG(static_cast<float>(width) / static_cast<float>(kPoints), png.data(), png.size()) ? image : nullptr;
}

class IconFetched : public CefDownloadImageCallback {
 public:
  IconFetched(std::string file, bool keep, std::function<void(CefRefPtr<CefImage>)> done)
      : file_(std::move(file)), keep_(keep), done_(std::move(done)) {}

  void OnDownloadImageFinished(const CefString& image_url, int http_status_code, CefRefPtr<CefImage> image) override {
    if (!image || image->IsEmpty()) return;
    int width = 0, height = 0;
    CefRefPtr<CefBinaryValue> data = image->GetAsPNG(2.0f, true, width, height);
    if (!data || data->GetSize() == 0) return;
    std::vector<unsigned char> png(data->GetSize());
    data->GetData(png.data(), png.size(), 0);
    CefRefPtr<CefImage> icon = Icon(png);
    if (!icon) return;
    if (keep_ && !file_.empty()) {
      Icons()[file_] = icon;
      std::error_code error;
      std::filesystem::create_directories(Folder(), error);
      std::ofstream(Folder() / core::PathFromUtf8(file_), std::ios::binary)
          .write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
    }
    done_(icon);
  }

 private:
  const std::string file_;
  const bool keep_;
  std::function<void(CefRefPtr<CefImage>)> done_;

  IMPLEMENT_REFCOUNTING(IconFetched);
};

}  // namespace

CefRefPtr<CefImage> KeptSiteIcon(const std::string& file) {
  CEF_REQUIRE_UI_THREAD();
  if (file.empty()) return nullptr;
  if (const auto it = Icons().find(file); it != Icons().end()) return it->second;
  CefRefPtr<CefImage>& icon = Icons()[file];  // null is kept too: the disk is asked once
  const std::filesystem::path path = Folder() / core::PathFromUtf8(file);
  std::error_code error;
  const auto size = std::filesystem::file_size(path, error);
  if (error || size > kLargestFile) return nullptr;
  std::ifstream in(path, std::ios::binary);
  icon = Icon(std::vector<unsigned char>(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()));
  return icon;
}

void FetchSiteIcon(CefRefPtr<CefBrowser> browser, const std::vector<CefString>& urls, const std::string& file, bool keep,
                   std::function<void(CefRefPtr<CefImage>)> done) {
  CEF_REQUIRE_UI_THREAD();
  if (urls.empty()) return;
  // A bitmap before an SVG, as the Mac's SiteIcon prefers.
  std::string chosen = urls.front().ToString();
  for (const CefString& url : urls) {
    const std::string address = url.ToString();
    if (address.find(".svg") != std::string::npos || address.rfind("data:image/svg", 0) == 0) continue;
    chosen = address;
    break;
  }
  browser->GetHost()->DownloadImage(chosen, true, 32, false, new IconFetched(file, keep, std::move(done)));
}

void LookAgainForSiteIcons() {
  CEF_REQUIRE_UI_THREAD();
  std::erase_if(Icons(), [](const auto& kept) { return !kept.second; });
}

CefRefPtr<CefImage> BlankSiteIcon() {
  static const CefRefPtr<CefImage> blank = [] {
    constexpr int kSide = kPoints * 2;
    std::vector<std::uint8_t> bgra(kSide * kSide * 4);
    for (int y = 0; y < kSide; ++y) {
      for (int x = 0; x < kSide; ++x) {
        // A ring of radius 10 and 2.4 wide, in Slate at half strength, its edge smoothed over a pixel.
        const double off = std::fabs(std::hypot(x - 15.5, y - 15.5) - 10) - 1.2;
        const double cover = 0.5 * (off <= -0.5 ? 1 : off >= 0.5 ? 0 : 0.5 - off);
        std::uint8_t* pixel = &bgra[(y * kSide + x) * 4];
        pixel[0] = static_cast<std::uint8_t>(0x80 * cover);
        pixel[1] = static_cast<std::uint8_t>(0x72 * cover);
        pixel[2] = static_cast<std::uint8_t>(0x6B * cover);
        pixel[3] = static_cast<std::uint8_t>(255 * cover);
      }
    }
    CefRefPtr<CefImage> image = CefImage::CreateImage();
    image->AddBitmap(2.0f, kSide, kSide, CEF_COLOR_TYPE_BGRA_8888, CEF_ALPHA_TYPE_PREMULTIPLIED, bgra.data(), bgra.size());
    return image;
  }();
  return blank;
}

void ForgetSiteIcons() {
  CEF_REQUIRE_UI_THREAD();
  Icons().clear();
  std::error_code error;
  // A tab's own icon names no site: it stays with its tab.
  for (std::filesystem::directory_iterator it(Folder(), error), end; !error && it != end; it.increment(error)) {
    if (!core::TabIconFile(core::PathToUtf8(it->path().stem())).empty()) continue;
    std::error_code left;
    std::filesystem::remove_all(it->path(), left);
  }
}

}  // namespace argo
