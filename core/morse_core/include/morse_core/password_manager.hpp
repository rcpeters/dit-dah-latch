#pragma once

#include <cstdint>
#include <string_view>

#include "morse_core/hal_interfaces.hpp"

namespace morse_core {

class PasswordManager {
 public:
  static constexpr size_t kSaltLen = 16;
  static constexpr size_t kHashLen = 32;
  static constexpr size_t kMinPasswordLen = 3;
  static constexpr size_t kMaxPasswordLen = 12;

  PasswordManager(IPasswordStore& store, IPlatformHal& hal);

  bool ensure_initialized(const uint8_t default_salt[kSaltLen],
                          const uint8_t default_hash[kHashLen]);

  static bool is_valid_password(std::string_view candidate);
  bool verify(std::string_view attempt) const;
  bool update(std::string_view current,
              std::string_view next1,
              std::string_view next2);

  void set_iterations(uint32_t iterations) { iterations_ = iterations; }
  uint32_t iterations() const { return iterations_; }
  bool is_default_password() const { return is_default_; }

 private:
  IPasswordStore& store_;
  IPlatformHal& hal_;
  uint8_t salt_[kSaltLen] = {};
  uint8_t hash_[kHashLen] = {};
  uint32_t iterations_ = 10000u;
  bool loaded_ = false;
  bool is_default_ = false;
};

}  // namespace morse_core
