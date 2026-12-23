#include "shell/tab_icon_pixels.h"

#include <algorithm>
#include <cmath>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d2d1.h>
#include <d2d1helper.h>
#include <dwrite.h>
#include <objbase.h>
#include <wincodec.h>
#include <wrl/client.h>
#endif

namespace argo {

#if defined(_WIN32)
namespace {

using Microsoft::WRL::ComPtr;

// The most pixels a side of a picture may claim, as the Mac's FaviconCache reads other files: a small file can claim
// 40000 and cost a GB.
constexpr UINT kLargestSide = 8192;

class Com {
 public:
  Com() : init_(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)) {}
  ~Com() {
    if (SUCCEEDED(init_)) CoUninitialize();
  }

 private:
  const HRESULT init_;
};

ComPtr<IWICImagingFactory> Imaging() {
  ComPtr<IWICImagingFactory> wic;
  CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic));
  return wic;
}

std::wstring Wide(const std::string& text) {
  const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
  std::wstring wide(static_cast<size_t>((std::max)(0, length)), L'\0');
  if (length > 0) MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), length);
  return wide;
}

}  // namespace

std::vector<std::uint8_t> EmojiPixels(const std::string& emoji, int side) {
  const std::wstring text = Wide(emoji);
  if (text.empty() || side <= 0) return {};
  const Com com;
  const ComPtr<IWICImagingFactory> wic = Imaging();
  ComPtr<IWICBitmap> bitmap;
  ComPtr<ID2D1Factory> direct2d;
  ComPtr<ID2D1RenderTarget> target;
  ComPtr<ID2D1SolidColorBrush> ink;
  ComPtr<IDWriteFactory> write;
  ComPtr<IDWriteTextFormat> format;
  const UINT pixels = static_cast<UINT>(side);
  const D2D1_RENDER_TARGET_PROPERTIES properties =
      D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
                                   D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
  // An emoji is about 1.35 times as wide as its font's size: this leaves it a hair of room on each side.
  const float size = static_cast<float>(side) * 0.72f;
  if (!wic || FAILED(wic->CreateBitmap(pixels, pixels, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &bitmap)) ||
      FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory), nullptr,
                               reinterpret_cast<void**>(direct2d.GetAddressOf()))) ||
      FAILED(direct2d->CreateWicBitmapRenderTarget(bitmap.Get(), properties, &target)) ||
      FAILED(target->CreateSolidColorBrush(D2D1::ColorF(0x111827), &ink)) ||
      FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                 reinterpret_cast<IUnknown**>(write.GetAddressOf()))) ||
      FAILED(write->CreateTextFormat(L"Segoe UI Emoji", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                                     DWRITE_FONT_STRETCH_NORMAL, size, L"", &format))) {
    return {};
  }
  format->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
  format->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
  format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
  target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
  const float edge = static_cast<float>(side);
  target->BeginDraw();
  target->Clear(D2D1::ColorF(0, 0));
  target->DrawText(text.c_str(), static_cast<UINT32>(text.size()), format.Get(), D2D1::RectF(0, 0, edge, edge),
                   ink.Get(), D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
  if (FAILED(target->EndDraw())) return {};
  std::vector<std::uint8_t> out(static_cast<size_t>(pixels) * pixels * 4);
  if (FAILED(bitmap->CopyPixels(nullptr, pixels * 4, static_cast<UINT>(out.size()), out.data()))) return {};
  return out;
}

std::vector<std::uint8_t> PicturePixels(const std::string& file, int side) {
  if (file.empty() || side <= 0) return {};
  const Com com;
  const ComPtr<IWICImagingFactory> wic = Imaging();
  ComPtr<IWICStream> stream;
  ComPtr<IWICBitmapDecoder> decoder;
  ComPtr<IWICBitmapFrameDecode> frame;
  ComPtr<IWICFormatConverter> converter;
  ComPtr<IWICBitmapScaler> scaler;
  UINT width = 0, height = 0;
  std::string bytes = file;  // the stream takes them as its own to write to
  if (!wic || FAILED(wic->CreateStream(&stream)) ||
      FAILED(stream->InitializeFromMemory(reinterpret_cast<BYTE*>(bytes.data()), static_cast<DWORD>(bytes.size()))) ||
      FAILED(wic->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &decoder)) ||
      FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&width, &height)) || !width || !height ||
      width > kLargestSide || height > kLargestSide || FAILED(wic->CreateFormatConverter(&converter)) ||
      FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0,
                                   WICBitmapPaletteTypeCustom)) ||
      FAILED(wic->CreateBitmapScaler(&scaler))) {
    return {};
  }
  const double scale = static_cast<double>(side) / (std::max)(width, height);
  const UINT square = static_cast<UINT>(side);
  const UINT wide = std::clamp(static_cast<UINT>(std::lround(width * scale)), 1u, square);
  const UINT tall = std::clamp(static_cast<UINT>(std::lround(height * scale)), 1u, square);
  if (FAILED(scaler->Initialize(converter.Get(), wide, tall, WICBitmapInterpolationModeFant))) return {};
  std::vector<std::uint8_t> drawn(static_cast<size_t>(wide) * tall * 4);
  if (FAILED(scaler->CopyPixels(nullptr, wide * 4, static_cast<UINT>(drawn.size()), drawn.data()))) return {};
  std::vector<std::uint8_t> out(static_cast<size_t>(square) * square * 4);
  const size_t left = (square - wide) / 2, top = (square - tall) / 2;
  for (size_t row = 0; row < tall; ++row) {
    std::copy_n(drawn.begin() + static_cast<std::ptrdiff_t>(row * wide * 4), static_cast<size_t>(wide) * 4,
                out.begin() + static_cast<std::ptrdiff_t>(((top + row) * square + left) * 4));
  }
  return out;
}

#else

std::vector<std::uint8_t> EmojiPixels(const std::string&, int) { return {}; }
std::vector<std::uint8_t> PicturePixels(const std::string&, int) { return {}; }

#endif

}  // namespace argo
