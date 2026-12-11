#include "core/capture.h"

#include <algorithm>
#include <cstdio>

namespace argo::core {

std::string FullPageCaptureParams(double width, double height) {
  char params[200];
  std::snprintf(params, sizeof(params),
                "{\"format\":\"png\",\"captureBeyondViewport\":true,\"clip\":{\"x\":0,\"y\":0,\"width\":%g,"
                "\"height\":%g,\"scale\":1}}",
                (std::max)(1.0, width), (std::min)((std::max)(1.0, height), kCaptureMaxHeight));
  return params;
}

std::vector<std::uint8_t> DibFromBgra(int width, int height, const std::vector<std::uint8_t>& bgra) {
  if (width <= 0 || height <= 0) return {};
  const size_t row = static_cast<size_t>(width) * 4;
  if (bgra.size() < row * static_cast<size_t>(height)) return {};
  std::vector<std::uint8_t> dib(40 + row * static_cast<size_t>(height), 0);
  auto put32 = [&](size_t at, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) dib[at + i] = static_cast<std::uint8_t>(v >> (8 * i));
  };
  put32(0, 40);                                  // biSize
  put32(4, static_cast<std::uint32_t>(width));   // biWidth
  put32(8, static_cast<std::uint32_t>(height));  // biHeight: positive, rows bottom-up
  dib[12] = 1;                                   // biPlanes
  dib[14] = 32;                                  // biBitCount
  put32(20, static_cast<std::uint32_t>(row * height));  // biSizeImage; biCompression BI_RGB (0)
  for (int y = 0; y < height; ++y) {
    std::copy_n(bgra.begin() + static_cast<std::ptrdiff_t>(row * y), row,
                dib.begin() + 40 + static_cast<std::ptrdiff_t>(row * (height - 1 - y)));
  }
  return dib;
}

}  // namespace argo::core
