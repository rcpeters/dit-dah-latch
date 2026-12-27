#pragma once

#include <cstddef>
#include <cstdint>

namespace morse_core::crypto {

inline constexpr size_t kSha256BlockSize = 64;
inline constexpr size_t kSha256DigestSize = 32;
inline constexpr uint32_t kDefaultPbkdf2Iterations = 10000u;

void sha256(const uint8_t* data, size_t len, uint8_t out_digest[kSha256DigestSize]);

void hmac_sha256(const uint8_t* key,
                 size_t key_len,
                 const uint8_t* msg,
                 size_t msg_len,
                 uint8_t out_mac[kSha256DigestSize]);

void pbkdf2_hmac_sha256(const uint8_t* password,
                        size_t password_len,
                        const uint8_t* salt,
                        size_t salt_len,
                        uint32_t iterations,
                        uint8_t* out_dk,
                        size_t dk_len);

bool constant_time_equal(const uint8_t* a, const uint8_t* b, size_t len);

}  // namespace morse_core::crypto
