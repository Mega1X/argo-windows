// An update's signature: ECDSA P-256 over the version and the installer's SHA-256, made with a key only the person
// who releases Argo holds (scripts/new-update-key.ps1, scripts/write-update-feed.ps1).
#pragma once

#include <string>

namespace argo::core {

// Whether `signature` (base64, r then s) is `public_key`'s (base64, X then Y) over this version and SHA-256. Checked
// by Windows; false anywhere else, and for anything malformed.
bool UpdateSignatureValid(const std::string& public_key, const std::string& version, const std::string& sha256,
                          const std::string& signature);

}  // namespace argo::core
