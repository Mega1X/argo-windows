#include "shell/page_menu.h"

#include <iterator>

#include "core/argocore.h"
#include "core/capture.h"
#include "include/base/cef_logging.h"
#include "include/cef_browser.h"
#include "shell/clipboard.h"

namespace argo {
namespace {

// The items by command, from MENU_ID_USER_FIRST on.
constexpr const char* kItems[] = {"linkTab",   "linkSplit",  "linkLittle", "linkIncognito", "linkSave", "linkCopy",
                                  "sourceTab", "sourceSave", "imageCopy",  "sourceCopy",    "copy",     "search",
                                  "back",      "forward",    "reload",     "savePageAs",    "print",    "viewSource",
                                  "inspect",   "pinTab",     "favoriteTab", "share",       "copyURLMarkdown",
                                  "captureFullPage", "capturePortrait", "pictureInPicture", "pageLens", "argoAskPage",
                                  "argoSummarizePage", "newBoost", "capturePage"};
constexpr int kSubmenu = MENU_ID_USER_FIRST + static_cast<int>(std::size(kItems));

int CommandFor(const std::string& item) {
  for (size_t i = 0; i < std::size(kItems); ++i) {
    if (item == kItems[i]) return MENU_ID_USER_FIRST + static_cast<int>(i);
  }
  return 0;
}

// Windows' menus read & as the key to press for an item.
std::string MenuTitle(const std::string& title) {
  std::string out;
  for (char c : title) out += c == '&' ? std::string("&&") : std::string(1, c);
  return out;
}

int MediaKind(cef_context_menu_media_type_t type) {
  return type == CM_MEDIATYPE_IMAGE ? 1 : type == CM_MEDIATYPE_VIDEO ? 2 : type == CM_MEDIATYPE_AUDIO ? 3 : 0;
}

class ImageFetched : public CefDownloadImageCallback {
 public:
  explicit ImageFetched(std::function<void(bool)> done) : done_(std::move(done)) {}

  void OnDownloadImageFinished(const CefString& image_url, int http_status_code, CefRefPtr<CefImage> image) override {
    const bool copied = image && !image->IsEmpty() && Copy(image);
    if (done_) done_(copied);
  }

 private:
  static bool Copy(CefRefPtr<CefImage> image) {
    int width = 0, height = 0;
    CefRefPtr<CefBinaryValue> png = image->GetAsPNG(1.0f, true, width, height);
    CefRefPtr<CefBinaryValue> pixels =
        image->GetAsBitmap(1.0f, CEF_COLOR_TYPE_BGRA_8888, CEF_ALPHA_TYPE_POSTMULTIPLIED, width, height);
    if (!png || !pixels) return false;
    std::vector<unsigned char> bytes(png->GetSize());
    png->GetData(bytes.data(), bytes.size(), 0);
    std::vector<std::uint8_t> bgra(pixels->GetSize());
    pixels->GetData(bgra.data(), bgra.size(), 0);
    return CopyImageToClipboard(bytes, core::DibFromBgra(width, height, bgra));
  }

  std::function<void(bool)> done_;

  IMPLEMENT_REFCOUNTING(ImageFetched);
};

}  // namespace

void CopyPageImage(CefRefPtr<CefBrowser> browser, const std::string& url, std::function<void(bool)> done) {
  browser->GetHost()->DownloadImage(url, false, 0, false, new ImageFetched(std::move(done)));
}

void FillPageMenu(CefRefPtr<CefBrowser> browser, CefRefPtr<CefContextMenuParams> params, CefRefPtr<CefMenuModel> model,
                  bool is_private, bool trace, bool goes_back, core::PageMenuPlace place) {
  const bool field = params->IsEditable();
  place.page = params->GetPageUrl().ToString();
  place.link = params->GetLinkUrl().ToString();
  place.source = params->GetSourceUrl().ToString();
  place.media = MediaKind(params->GetMediaType());
  place.selection = params->GetSelectionText().ToString();
  place.field = field;
  place.can_go_back = goes_back || browser->CanGoBack();
  place.can_go_forward = browser->CanGoForward();
  place.is_private = is_private;
  const std::vector<core::PageMenuRow> rows = core::PageMenuRows(place);
  if (rows.empty()) return;  // without ArgoCore the engine's menu stays
  if (field) {
    model->AddSeparator();
  } else {
    model->Clear();
  }
  std::string listed;
  CefRefPtr<CefMenuModel> into = model;
  for (const core::PageMenuRow& row : rows) {
    if (row.id == ">") {
      into = model->AddSubMenu(kSubmenu, MenuTitle(row.title));
      continue;
    }
    if (row.id == "<") {
      into = model;
      continue;
    }
    const int command = CommandFor(row.id);
    if (!command) {
      into->AddSeparator();
      continue;
    }
    into->AddItem(command, MenuTitle(row.title));
    into->SetEnabled(command, row.enabled);
    listed += (listed.empty() ? "" : ", ") + row.id;
  }
  if (trace) LOG(WARNING) << "check: page menu: " << listed;
}

std::string PageMenuItem(int command_id) {
  const int index = command_id - MENU_ID_USER_FIRST;
  return index >= 0 && index < static_cast<int>(std::size(kItems)) ? kItems[index] : "";
}

bool RunPageMenuItem(const std::string& item, CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                     CefRefPtr<CefContextMenuParams> params, bool trace) {
  if (trace) LOG(WARNING) << "check: page menu: picked " << item;
  CefRefPtr<CefBrowserHost> host = browser->GetHost();
  if (item == "linkSave") {
    host->StartDownload(params->GetLinkUrl());
  } else if (item == "linkCopy") {
    CopyToClipboard(params->GetUnfilteredLinkUrl().ToString());
  } else if (item == "sourceSave") {
    host->StartDownload(params->GetSourceUrl());
  } else if (item == "sourceCopy") {
    CopyToClipboard(params->GetSourceUrl().ToString());
  } else if (item == "copy") {
    frame->Copy();
  } else if (item == "back") {
    browser->GoBack();
  } else if (item == "forward") {
    browser->GoForward();
  } else if (item == "reload") {
    browser->Reload();
  } else if (item == "print") {
    host->Print();
  } else {
    return false;
  }
  return true;
}

}  // namespace argo
