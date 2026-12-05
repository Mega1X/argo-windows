#include "core/profile.h"

namespace argo::core {
namespace {

bool Has(const std::optional<std::string>& v) { return v && !v->empty(); }

}  // namespace

std::filesystem::path PathFromUtf8(const std::string& utf8) {
  return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
}

std::string PathToUtf8(const std::filesystem::path& path) {
  const std::u8string utf8 = path.u8string();
  return std::string(utf8.begin(), utf8.end());
}

std::optional<ProfilePaths> ResolveProfile(const std::optional<std::string>& argo_data_dir,
                                           const std::optional<std::string>& local_app_data,
                                           const std::optional<std::string>& home) {
  std::filesystem::path data;
  if (Has(argo_data_dir)) {
    data = PathFromUtf8(*argo_data_dir);
  } else if (Has(local_app_data)) {
    data = PathFromUtf8(*local_app_data) / "Argo";
  } else if (Has(home)) {
    data = PathFromUtf8(*home) / ".argo";
  } else {
    return std::nullopt;
  }
  return ProfilePaths{data, data / "Profile", data / "argo.log"};
}

}  // namespace argo::core
