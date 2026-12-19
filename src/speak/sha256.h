// SHA-256 (FIPS 180-4), for checking Argo Speak's model file against the digest the Mac pins.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace argo::speak {

class Sha256 {
 public:
  Sha256();
  void Update(const void* data, size_t size);
  // The digest as 64 lowercase hex digits; the object is spent afterwards.
  std::string Hex();

 private:
  void Block(const uint8_t* block);
  std::array<uint32_t, 8> h_;
  std::array<uint8_t, 64> buffer_{};
  size_t used_ = 0;
  uint64_t bytes_ = 0;
};

}  // namespace argo::speak
