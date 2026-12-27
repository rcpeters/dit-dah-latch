#include <cstdio>
#include <cstring>
#include <string>

#include "morse_core/crypto.hpp"
#include "morse_core/password_manager.hpp"
#include "test_harness.hpp"

using namespace morse_core;

namespace {

std::string to_hex(const uint8_t* data, size_t len) {
  static constexpr char kHex[] = "0123456789abcdef";
  std::string s;
  s.reserve(len * 2);
  for (size_t i = 0; i < len; ++i) {
    s.push_back(kHex[(data[i] >> 4) & 0x0F]);
    s.push_back(kHex[data[i] & 0x0F]);
  }
  return s;
}

class FakeHal : public IPlatformHal {
 public:
  uint32_t now_ms() const override { return 0; }
  bool is_button_pressed() const override { return false; }
  void set_lock_energized(bool) override {}
  void set_led(bool) override {}
  void set_buzzer_hz(uint16_t) override {}
  void fill_random(uint8_t* dst, size_t len) override {
    for (size_t i = 0; i < len; ++i) {
      dst[i] = static_cast<uint8_t>(seed_ + i * 17u);
    }
    seed_ += 31u;
  }
  void on_event(const LockEvent&) override {}

 private:
  uint8_t seed_ = 0x42;
};

class MemoryStore : public IPasswordStore {
 public:
  bool has_creds = false;
  uint8_t salt[16] = {};
  uint8_t hash[32] = {};
  uint32_t unlock_ms = 4000;
  uint8_t fail_cnt = 0;

  bool load_credentials(uint8_t out_salt[16], uint8_t out_hash[32]) override {
    if (!has_creds) return false;
    std::memcpy(out_salt, salt, 16);
    std::memcpy(out_hash, hash, 32);
    return true;
  }
  bool save_credentials(const uint8_t in_salt[16], const uint8_t in_hash[32]) override {
    std::memcpy(salt, in_salt, 16);
    std::memcpy(hash, in_hash, 32);
    has_creds = true;
    return true;
  }
  uint32_t load_unlock_ms(uint32_t fallback_ms) override {
    return has_creds ? unlock_ms : fallback_ms;
  }
  bool save_unlock_ms(uint32_t ms) override {
    unlock_ms = ms;
    return true;
  }
  uint8_t load_fail_count() override { return fail_cnt; }
  bool save_fail_count(uint8_t c) override {
    fail_cnt = c;
    return true;
  }
};

}  // namespace

TEST_CASE(sha256_standard_vectors) {
  uint8_t out[32];
  crypto::sha256(nullptr, 0, out);
  CHECK_EQ(to_hex(out, 32),
           std::string("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));

  const char* msg = "abc";
  crypto::sha256(reinterpret_cast<const uint8_t*>(msg), 3, out);
  CHECK_EQ(to_hex(out, 32),
           std::string("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
}

TEST_CASE(pbkdf2_hmac_sha256_rfc_vector) {
  // RFC 7914 / standard PBKDF2-HMAC-SHA256 vector:
  // password="password", salt="salt", c=1, dkLen=32
  const char* pw = "password";
  const char* salt = "salt";
  uint8_t dk[32];
  crypto::pbkdf2_hmac_sha256(
      reinterpret_cast<const uint8_t*>(pw), 8,
      reinterpret_cast<const uint8_t*>(salt), 4, 1, dk, 32);
  CHECK_EQ(to_hex(dk, 32),
           std::string("120fb6cffcf8b32c43e7225256c4f837a86548c92ccc35480805987cb70be17b"));

  // c=4096, dkLen=32
  crypto::pbkdf2_hmac_sha256(
      reinterpret_cast<const uint8_t*>(pw), 8,
      reinterpret_cast<const uint8_t*>(salt), 4, 4096, dk, 32);
  CHECK_EQ(to_hex(dk, 32),
           std::string("c5e478d59288c841aa530db6845c4c8d962893a001ce4e11a4963873aa98134a"));
}

TEST_CASE(password_validation_rules) {
  CHECK(!PasswordManager::is_valid_password(""));
  CHECK(!PasswordManager::is_valid_password("AB"));
  CHECK(!PasswordManager::is_valid_password("SET"));
  CHECK(!PasswordManager::is_valid_password("1234567890123"));  // 13 chars
  CHECK(!PasswordManager::is_valid_password("owl"));            // lowercase
  CHECK(!PasswordManager::is_valid_password("OW-L"));           // punctuation
  CHECK(PasswordManager::is_valid_password("OWL"));
  CHECK(PasswordManager::is_valid_password("SET1"));
  CHECK(PasswordManager::is_valid_password("123456789012"));    // 12 chars
}

TEST_CASE(password_manager_seed_verify_update) {
  FakeHal hal;
  MemoryStore store;
  PasswordManager pm(store, hal);
  pm.set_iterations(100);

  uint8_t init_salt[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
  uint8_t init_hash[32];
  crypto::pbkdf2_hmac_sha256(reinterpret_cast<const uint8_t*>("OWL"), 3,
                             init_salt, 16, 100, init_hash, 32);

  CHECK(pm.ensure_initialized(init_salt, init_hash));
  CHECK(pm.verify("OWL"));
  CHECK(!pm.verify("FOX"));
  CHECK(!pm.verify("OW"));

  // Mismatch / bad current / reserved SET must fail
  CHECK(!pm.update("BAD", "FOX", "FOX"));
  CHECK(!pm.update("OWL", "FOX", "DOG"));
  CHECK(!pm.update("OWL", "SET", "SET"));
  CHECK(!pm.update("OWL", "AB", "AB"));
  CHECK(pm.verify("OWL"));

  // Valid update swaps salt & hash atomically
  CHECK(pm.update("OWL", "FOX9", "FOX9"));
  CHECK(!pm.verify("OWL"));
  CHECK(pm.verify("FOX9"));
  CHECK(std::memcmp(store.salt, init_salt, 16) != 0);
}

int main() { return test_harness::run_all(); }
