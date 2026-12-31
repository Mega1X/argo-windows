#include "core/update_signature.h"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>

#include <cstring>
#include <optional>
#include <vector>
#endif

namespace argo::core {

#if defined(_WIN32)
namespace {

// Standard base64 of exactly `size` bytes.
std::optional<std::vector<unsigned char>> Decode(const std::string& text, size_t size) {
  if (text.size() != (size + 2) / 3 * 4) return std::nullopt;
  std::vector<unsigned char> bytes;
  unsigned value = 0;
  int bits = 0;
  for (const char c : text) {
    if (c == '=') break;
    const int six = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26
                    : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : -1;
    if (six < 0) return std::nullopt;
    value = (value << 6 | static_cast<unsigned>(six)) & 0xFFFFFF;
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      bytes.push_back(static_cast<unsigned char>(value >> bits));
    }
  }
  if (bytes.size() != size) return std::nullopt;
  return bytes;
}

}  // namespace
#endif

bool UpdateSignatureValid(const std::string& public_key, const std::string& version, const std::string& sha256,
                          const std::string& signature) {
#if defined(_WIN32)
  const auto point = Decode(public_key, 64);
  auto made = Decode(signature, 64);
  if (!point || !made) return false;
  // As scripts/write-update-feed.ps1 signs it.
  std::string text = "argo-update\n" + version + "\n" + sha256 + "\n";

  unsigned char digest[32] = {};
  BCRYPT_ALG_HANDLE hashing = nullptr;
  bool ok = BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&hashing, BCRYPT_SHA256_ALGORITHM, nullptr, 0)) &&
            BCRYPT_SUCCESS(BCryptHash(hashing, nullptr, 0, reinterpret_cast<PUCHAR>(text.data()),
                                      static_cast<ULONG>(text.size()), digest, sizeof digest));
  if (hashing) BCryptCloseAlgorithmProvider(hashing, 0);

  std::vector<unsigned char> blob(sizeof(BCRYPT_ECCKEY_BLOB) + point->size());
  const BCRYPT_ECCKEY_BLOB header{BCRYPT_ECDSA_PUBLIC_P256_MAGIC, 32};
  std::memcpy(blob.data(), &header, sizeof header);
  std::memcpy(blob.data() + sizeof header, point->data(), point->size());
  BCRYPT_ALG_HANDLE verifying = nullptr;
  BCRYPT_KEY_HANDLE key = nullptr;
  ok = ok && BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&verifying, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0)) &&
       BCRYPT_SUCCESS(BCryptImportKeyPair(verifying, nullptr, BCRYPT_ECCPUBLIC_BLOB, &key, blob.data(),
                                          static_cast<ULONG>(blob.size()), 0)) &&
       BCRYPT_SUCCESS(BCryptVerifySignature(key, nullptr, digest, sizeof digest, made->data(),
                                            static_cast<ULONG>(made->size()), 0));
  if (key) BCryptDestroyKey(key);
  if (verifying) BCryptCloseAlgorithmProvider(verifying, 0);
  return ok;
#else
  (void)public_key;
  (void)version;
  (void)sha256;
  (void)signature;
  return false;
#endif
}

}  // namespace argo::core
