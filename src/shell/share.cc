#include "shell/share.h"

#if defined(_WIN32)
#include <windows.h>
#include <roapi.h>
#include <shobjidl_core.h>
#include <windows.applicationmodel.datatransfer.h>
#include <windows.foundation.h>
#include <wrl/client.h>
#include <wrl/event.h>
#include <wrl/wrappers/corewrappers.h>
#endif

namespace argo {

#if defined(_WIN32)
namespace {

using ABI::Windows::ApplicationModel::DataTransfer::DataRequestedEventArgs;
using ABI::Windows::ApplicationModel::DataTransfer::DataTransferManager;
using ABI::Windows::ApplicationModel::DataTransfer::IDataPackage;
using ABI::Windows::ApplicationModel::DataTransfer::IDataPackage2;
using ABI::Windows::ApplicationModel::DataTransfer::IDataPackagePropertySet;
using ABI::Windows::ApplicationModel::DataTransfer::IDataRequest;
using ABI::Windows::ApplicationModel::DataTransfer::IDataRequestedEventArgs;
using ABI::Windows::ApplicationModel::DataTransfer::IDataTransferManager;
using ABI::Windows::Foundation::IUriRuntimeClass;
using ABI::Windows::Foundation::IUriRuntimeClassFactory;
using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;
using Microsoft::WRL::Wrappers::HStringReference;

std::wstring Wide(const std::string& utf8) {
  if (utf8.empty()) return std::wstring();
  const int length = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
  std::wstring wide(static_cast<size_t>(length > 0 ? length : 0), L'\0');
  if (length > 0) MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), wide.data(), length);
  return wide;
}

// The window's manager and its handler, kept until the next share from that window replaces them.
struct Registration {
  HWND window = nullptr;
  ComPtr<IDataTransferManager> manager;
  EventRegistrationToken token = {};
};

Registration& Last() {
  static Registration registration;
  return registration;
}

}  // namespace
#endif

std::string SharePage(CefRefPtr<CefWindow> window, const std::string& title, const std::string& url, bool show) {
#if defined(_WIN32)
  if (!window || url.empty()) return "no page";
  HWND hwnd = window->GetWindowHandle();
  if (!hwnd) return "no window";
  ComPtr<IDataTransferManagerInterop> interop;
  HRESULT result = RoGetActivationFactory(
      HStringReference(RuntimeClass_Windows_ApplicationModel_DataTransfer_DataTransferManager).Get(),
      IID_PPV_ARGS(&interop));
  if (FAILED(result) || !interop) return "Windows has no Share window";
  ComPtr<IDataTransferManager> manager;
  result = interop->GetForWindow(hwnd, IID_PPV_ARGS(&manager));
  if (FAILED(result) || !manager) return "Windows won't share from this window";

  Registration& last = Last();
  if (last.manager) last.manager->remove_DataRequested(last.token);
  last = Registration{};

  const std::wstring wide_title = Wide(title.empty() ? url : title);
  const std::wstring wide_url = Wide(url);
  EventRegistrationToken token = {};
  result = manager->add_DataRequested(
      Callback<ABI::Windows::Foundation::ITypedEventHandler<DataTransferManager*, DataRequestedEventArgs*>>(
          [wide_title, wide_url](IDataTransferManager*, IDataRequestedEventArgs* args) -> HRESULT {
            ComPtr<IDataRequest> request;
            ComPtr<IDataPackage> data;
            ComPtr<IDataPackagePropertySet> properties;
            if (FAILED(args->get_Request(&request)) || FAILED(request->get_Data(&data))) return S_OK;
            if (SUCCEEDED(data->get_Properties(&properties))) {
              properties->put_Title(HStringReference(wide_title.c_str()).Get());
            }
            ComPtr<IUriRuntimeClassFactory> uris;
            ComPtr<IUriRuntimeClass> uri;
            ComPtr<IDataPackage2> links;
            if (SUCCEEDED(RoGetActivationFactory(HStringReference(RuntimeClass_Windows_Foundation_Uri).Get(),
                                                 IID_PPV_ARGS(&uris))) &&
                SUCCEEDED(uris->CreateUri(HStringReference(wide_url.c_str()).Get(), &uri)) &&
                SUCCEEDED(data.As(&links))) {
              links->SetWebLink(uri.Get());
            }
            data->SetText(HStringReference(wide_url.c_str()).Get());
            return S_OK;
          })
          .Get(),
      &token);
  if (FAILED(result)) return "Windows didn't take the link";
  last.window = hwnd;
  last.manager = manager;
  last.token = token;
  if (!show) return "ready";
  return SUCCEEDED(interop->ShowShareUIForWindow(hwnd)) ? "shared" : "Windows didn't open its Share window";
#else
  (void)window;
  (void)title;
  (void)url;
  (void)show;
  return "sharing is for Windows";
#endif
}

}  // namespace argo
