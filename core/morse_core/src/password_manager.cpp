#include "morse_core/password_manager.hpp"

#include <cstring>

#include "morse_core/crypto.hpp"

namespace morse_core {

PasswordManager::PasswordManager(IPasswordStore& store, IPlatformHal& hal)
    : store_(store), hal_(hal) {}

bool PasswordManager::ensure_initialized(const uint8_t default_salt[kSaltLen],
                                         const uint8_t default_hash[kHashLen]) {
  if (store_.load_credentials(salt_, hash_)) {
    loaded_ = true;
    is_default_ =
        crypto::constant_time_equal(salt_, default_salt, kSaltLen) &&
        crypto::constant_time_equal(hash_, default_hash, kHashLen);
    return true;
  }
  std::memcpy(salt_, default_salt, kSaltLen);
  std::memcpy(hash_, default_hash, kHashLen);
  loaded_ = store_.save_credentials(salt_, hash_);
  is_default_ = loaded_;
  return loaded_;
}

bool PasswordManager::is_valid_password(std::string_view candidate) {
  if (candidate.size() < kMinPasswordLen || candidate.size() > kMaxPasswordLen) {
    return false;
  }
  if (candidate == "SET") {
    return false;
  }
  for (char c : candidate) {
    const bool is_upper = (c >= 'A' && c <= 'Z');
    const bool is_digit = (c >= '0' && c <= '9');
    if (!is_upper && !is_digit) {
      return false;
    }
  }
  return true;
}

bool PasswordManager::verify(std::string_view attempt) const {
  if (!loaded_ || attempt.empty() || attempt.size() > kMaxPasswordLen) {
    return false;
  }
  uint8_t derived[kHashLen];
  crypto::pbkdf2_hmac_sha256(
      reinterpret_cast<const uint8_t*>(attempt.data()), attempt.size(), salt_,
      kSaltLen, iterations_, derived, kHashLen);
  const bool match = crypto::constant_time_equal(derived, hash_, kHashLen);
  std::memset(derived, 0, sizeof(derived));
  return match;
}

bool PasswordManager::update(std::string_view current,
                             std::string_view next1,
                             std::string_view next2) {
  if (!loaded_) return false;
  if (!verify(current)) return false;
  if (next1 != next2) return false;
  if (!is_valid_password(next1)) return false;

  uint8_t new_salt[kSaltLen];
  uint8_t new_hash[kHashLen];
  hal_.fill_random(new_salt, kSaltLen);
  crypto::pbkdf2_hmac_sha256(
      reinterpret_cast<const uint8_t*>(next1.data()), next1.size(), new_salt,
      kSaltLen, iterations_, new_hash, kHashLen);

  if (!store_.save_credentials(new_salt, new_hash)) {
    std::memset(new_salt, 0, sizeof(new_salt));
    std::memset(new_hash, 0, sizeof(new_hash));
    return false;
  }

  std::memcpy(salt_, new_salt, kSaltLen);
  std::memcpy(hash_, new_hash, kHashLen);
  is_default_ = false;
  std::memset(new_salt, 0, sizeof(new_salt));
  std::memset(new_hash, 0, sizeof(new_hash));
  return true;
}

}  // namespace morse_core
