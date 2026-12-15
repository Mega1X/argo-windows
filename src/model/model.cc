// argo-model.exe: Argo's door to Windows' on-device language model. Argo runs it only while Max is on; it has no
// window and never reaches the network.
//
//   argo-model.exe --status           one line of JSON: {"identity", "package", "state", "error"}
//   argo-model.exe --setup <folder>   gives argo-model.exe in <folder> its package identity: installs the Windows
//                                     App Runtime's framework package (model\Microsoft.WindowsAppRuntime.2.msix)
//                                     when it's missing, makes the PC's own key (Windows asks once, as
//                                     administrator, to trust it for packages), signs a copy of model\argo-identity.msix with the PC's own
//                                     key and registers it with <folder> as its external location. One line of
//                                     JSON: {"ok", "step", "error"}
//   argo-model.exe --remove           unregisters the package and deletes the PC's key for it
//   argo-model.exe --trust <file>     (run as administrator by --setup, once) trusts Argo's certificate in <file>
//                                     for packages on this PC
//
// "state" is Windows' answer for its language model: ready, notReady (Windows can still fetch it), notSupported
// (this PC can't run it), disabledByUser (off in Windows' privacy settings) or unavailable (no identity yet, no
// Windows App Runtime, or an error).

#include <windows.h>
#include <appmodel.h>
#include <shlobj.h>

#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Management.Deployment.h>
#include <winrt/Windows.ApplicationModel.h>
#include <winrt/Windows.System.h>
#include <winrt/Microsoft.Windows.AI.h>
#include <winrt/Microsoft.Windows.AI.Text.h>

#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include "signing.h"

namespace {

namespace deployment = winrt::Windows::Management::Deployment;
using winrt::Windows::Foundation::Uri;

constexpr wchar_t kPackageName[] = L"ArgoWindows";
constexpr wchar_t kFrameworkFamily[] = L"Microsoft.WindowsAppRuntime.2_8wekyb3d8bbwe";

std::string Utf8(std::wstring_view text) {
  if (text.empty()) return std::string();
  const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr,
                                       nullptr);
  std::string result(size, '\0');
  WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size, nullptr, nullptr);
  return result;
}

std::string Json(std::string_view text) {
  std::string result = "\"";
  for (const char c : text) {
    switch (c) {
      case '"': result += "\\\""; break;
      case '\\': result += "\\\\"; break;
      case '\n': result += "\\n"; break;
      case '\r': result += "\\r"; break;
      case '\t': result += "\\t"; break;
      default:
        if (static_cast<unsigned char>(c) < 0x20) {
          char escaped[8];
          std::snprintf(escaped, sizeof escaped, "\\u%04x", static_cast<unsigned>(static_cast<unsigned char>(c)));
          result += escaped;
        } else {
          result += c;
        }
    }
  }
  return result + '"';
}

void Print(const std::string& line) {
  std::fwrite(line.data(), 1, line.size(), stdout);
  std::fputc('\n', stdout);
  std::fflush(stdout);
}

std::string Error(const winrt::hresult_error& e) {
  return argo::model::Describe(e.code()) + (e.message().empty() ? "" : " (" + Utf8(e.message()) + ")");
}

// A file: URI for a path, as PackageManager takes it.
Uri FileUri(const std::filesystem::path& path) {
  std::wstring text = std::filesystem::absolute(path).wstring();
  for (wchar_t& c : text) {
    if (c == L'\\') c = L'/';
  }
  std::wstring escaped;
  for (const wchar_t c : text) {
    if (c == L' ') {
      escaped += L"%20";
    } else if (c == L'#') {
      escaped += L"%23";
    } else if (c == L'%') {
      escaped += L"%25";
    } else {
      escaped += c;
    }
  }
  return Uri(L"file:///" + escaped);
}

// This process's package family, empty without identity.
std::wstring OwnFamily() {
  UINT32 length = 0;
  if (GetCurrentPackageFamilyName(&length, nullptr) != ERROR_INSUFFICIENT_BUFFER) return std::wstring();
  std::wstring family(length, L'\0');
  if (GetCurrentPackageFamilyName(&length, family.data()) != ERROR_SUCCESS) return std::wstring();
  family.resize(length ? length - 1 : 0);
  return family;
}

std::string StateName(winrt::Microsoft::Windows::AI::AIFeatureReadyState state, std::string* error) {
  using winrt::Microsoft::Windows::AI::AIFeatureReadyState;
  switch (state) {
    case AIFeatureReadyState::Ready: return "ready";
    case AIFeatureReadyState::NotReady: return "notReady";
    case AIFeatureReadyState::NotSupportedOnCurrentSystem: return "notSupported";
    case AIFeatureReadyState::DisabledByUser: return "disabledByUser";
    default:
      *error = "ready state " + std::to_string(static_cast<int>(state));
      return "unavailable";
  }
}

int Status() {
  const std::wstring family = OwnFamily();
  std::string state = "unavailable";
  std::string error;
  if (family.empty()) {
    error = "no package identity";
  } else {
    try {
      state = StateName(winrt::Microsoft::Windows::AI::Text::LanguageModel::GetReadyState(), &error);
    } catch (const winrt::hresult_error& e) {
      error = Error(e);
    }
  }
  std::string package;
  if (!family.empty()) {
    try {
      const auto version = winrt::Windows::ApplicationModel::Package::Current().Id().Version();
      package = std::to_string(version.Major) + "." + std::to_string(version.Minor) + "." +
                std::to_string(version.Build) + "." + std::to_string(version.Revision);
    } catch (const winrt::hresult_error&) {
    }
  }
  Print(std::string("{\"identity\":") + (family.empty() ? "false" : "true") + ",\"package\":" + Json(package) +
        ",\"state\":" + Json(state) + ",\"error\":" + Json(error) + "}");
  return 0;
}

// Waits for a deployment and gives its error, empty when it worked.
std::string Deployed(const winrt::Windows::Foundation::IAsyncOperationWithProgress<
                     deployment::DeploymentResult, deployment::DeploymentProgress>& operation) {
  try {
    const deployment::DeploymentResult result = operation.get();
    if (result.ExtendedErrorCode() != winrt::hresult(S_OK)) {
      return argo::model::Describe(result.ExtendedErrorCode()) + " (" + Utf8(result.ErrorText()) + ")";
    }
    return std::string();
  } catch (const winrt::hresult_error& e) {
    return Error(e);
  }
}

// Argo's registered packages, newest first doesn't matter: there is at most one.
std::vector<winrt::hstring> RegisteredPackages(deployment::PackageManager& manager) {
  std::vector<winrt::hstring> found;
  for (const auto& package : manager.FindPackagesForUser(L"")) {
    if (package.Id().Name() == kPackageName) found.push_back(package.Id().FullName());
  }
  return found;
}

int Fail(const char* step, const std::string& error) {
  Print(std::string("{\"ok\":false,\"step\":") + Json(step) + ",\"error\":" + Json(error) + "}");
  return 1;
}

std::filesystem::path ModelDataFolder() {
  PWSTR local = nullptr;
  std::filesystem::path folder;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local))) folder = local;
  CoTaskMemFree(local);
  return folder / L"Argo" / L"Model";
}

// Whether Argo's package of this version is registered with `folder` as its external location already.
bool AlreadySetUp(deployment::PackageManager& manager, const std::filesystem::path& folder) {
  try {
    for (const auto& package : manager.FindPackagesForUser(L"")) {
      if (package.Id().Name() != kPackageName) continue;
      const auto v = package.Id().Version();
      const std::wstring version = std::to_wstring(v.Major) + L"." + std::to_wstring(v.Minor) + L"." +
                                   std::to_wstring(v.Build) + L"." + std::to_wstring(v.Revision);
      if (version != ARGO_PACKAGE_VERSION) return false;
      std::error_code io;
      const auto external = std::filesystem::weakly_canonical(std::wstring(package.EffectiveExternalPath()), io);
      const auto ours = std::filesystem::weakly_canonical(folder, io);
      return _wcsicmp(external.wstring().c_str(), ours.wstring().c_str()) == 0;
    }
  } catch (const winrt::hresult_error&) {
  }
  return false;
}

int Setup(const std::filesystem::path& folder) {
  deployment::PackageManager manager;
  if (AlreadySetUp(manager, folder)) {
    Print("{\"ok\":true,\"step\":\"already\",\"error\":\"\"}");
    return 0;
  }
  // 1. The Windows App Runtime's framework, which Windows signs, when no copy as new is installed.
  bool has_framework = false;
  try {
    for (const auto& package : manager.FindPackagesForUser(L"", kFrameworkFamily)) {
      const auto v = package.Id().Version();
      if (package.Id().Architecture() == winrt::Windows::System::ProcessorArchitecture::X64 &&
          (v.Major > 2 || (v.Major == 2 && v.Minor >= 7))) {
        has_framework = true;
      }
    }
  } catch (const winrt::hresult_error&) {
  }
  if (!has_framework) {
    const std::filesystem::path runtime = folder / L"model" / L"Microsoft.WindowsAppRuntime.2.msix";
    if (!std::filesystem::exists(runtime)) return Fail("framework", "no " + Utf8(runtime.wstring()));
    const std::string error = Deployed(manager.AddPackageAsync(FileUri(runtime), nullptr,
                                                               deployment::DeploymentOptions::None));
    if (!error.empty()) return Fail("framework", error);
  }

  // 2. The PC's own key, trusted by this person only.
  std::string error;
  PCCERT_CONTEXT certificate = argo::model::LocalCertificate(&error);
  if (!certificate) return Fail("certificate", error);
  if (!argo::model::TrustForPackages(certificate, &error)) {
    CertFreeCertificateContext(certificate);
    return Fail("trust", error);
  }

  // 3. A copy of the identity package, signed with it.
  const std::filesystem::path source = folder / L"model" / L"argo-identity.msix";
  const std::filesystem::path data = ModelDataFolder();
  const std::filesystem::path signed_copy = data / L"argo-identity.msix";
  std::error_code io;
  std::filesystem::create_directories(data, io);
  std::filesystem::copy_file(source, signed_copy, std::filesystem::copy_options::overwrite_existing, io);
  if (io) {
    CertFreeCertificateContext(certificate);
    return Fail("copy", Utf8(source.wstring()) + ": " + io.message());
  }
  const bool signed_ok = argo::model::SignPackage(signed_copy.wstring(), certificate, &error);
  CertFreeCertificateContext(certificate);
  if (!signed_ok) return Fail("sign", error);

  // 4. Registered with Argo's folder as its external location. A newer version updates the one there; the same
  // version somewhere else (Argo moved) replaces it.
  for (const auto& package : manager.FindPackagesForUser(L"")) {
    if (package.Id().Name() != kPackageName) continue;
    const auto v = package.Id().Version();
    const std::wstring version = std::to_wstring(v.Major) + L"." + std::to_wstring(v.Minor) + L"." +
                                 std::to_wstring(v.Build) + L"." + std::to_wstring(v.Revision);
    if (version == ARGO_PACKAGE_VERSION) Deployed(manager.RemovePackageAsync(package.Id().FullName()));
  }
  deployment::AddPackageOptions options;
  options.ExternalLocationUri(FileUri(folder));
  error = Deployed(manager.AddPackageByUriAsync(FileUri(signed_copy), options));
  if (!error.empty()) return Fail("register", error);
  Print("{\"ok\":true,\"step\":\"done\",\"error\":\"\"}");
  return 0;
}

int Remove() {
  deployment::PackageManager manager;
  std::string error;
  try {
    for (const winrt::hstring& package : RegisteredPackages(manager)) {
      const std::string removed = Deployed(manager.RemovePackageAsync(package));
      if (!removed.empty()) error = removed;
    }
  } catch (const winrt::hresult_error& e) {
    error = Error(e);
  }
  argo::model::RemoveCertificates();
  std::error_code io;
  std::filesystem::remove(ModelDataFolder() / L"argo-identity.msix", io);
  Print(std::string("{\"ok\":") + (error.empty() ? "true" : "false") + ",\"step\":\"remove\",\"error\":" +
        Json(error) + "}");
  return error.empty() ? 0 : 1;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
  winrt::init_apartment(winrt::apartment_type::multi_threaded);
  const std::wstring mode = argc > 1 ? argv[1] : L"";
  try {
    if (mode == L"--status") return Status();
    if (mode == L"--setup" && argc > 2) return Setup(std::filesystem::path(argv[2]));
    if (mode == L"--remove") return Remove();
    if (mode == L"--trust" && argc > 2) return argo::model::TrustCertificateFile(argv[2]);
  } catch (const winrt::hresult_error& e) {
    return Fail("error", Error(e));
  } catch (const std::exception& e) {
    return Fail("error", e.what());
  }
  std::fputs("argo-model.exe --status | --setup <folder> | --remove\n", stderr);
  return 2;
}
