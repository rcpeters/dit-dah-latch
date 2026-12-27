#include "morse_core/crypto.hpp"

#include <cstring>

namespace morse_core::crypto {
namespace {

constexpr uint32_t kK[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,
    0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
    0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu,
    0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u,
    0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
    0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u,
    0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u,
    0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
    0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u,
};

inline uint32_t rotr(uint32_t x, uint32_t n) {
  return (x >> n) | (x << (32u - n));
}

struct Sha256Ctx {
  uint32_t state[8];
  uint64_t bitlen;
  uint8_t data[64];
  size_t datalen;
};

void sha256_transform(Sha256Ctx* ctx, const uint8_t block[64]) {
  uint32_t m[64];
  for (size_t i = 0; i < 16; ++i) {
    m[i] = (static_cast<uint32_t>(block[i * 4]) << 24) |
           (static_cast<uint32_t>(block[i * 4 + 1]) << 16) |
           (static_cast<uint32_t>(block[i * 4 + 2]) << 8) |
           static_cast<uint32_t>(block[i * 4 + 3]);
  }
  for (size_t i = 16; i < 64; ++i) {
    uint32_t s0 = rotr(m[i - 15], 7) ^ rotr(m[i - 15], 18) ^ (m[i - 15] >> 3);
    uint32_t s1 = rotr(m[i - 2], 17) ^ rotr(m[i - 2], 19) ^ (m[i - 2] >> 10);
    m[i] = m[i - 16] + s0 + m[i - 7] + s1;
  }

  uint32_t a = ctx->state[0];
  uint32_t b = ctx->state[1];
  uint32_t c = ctx->state[2];
  uint32_t d = ctx->state[3];
  uint32_t e = ctx->state[4];
  uint32_t f = ctx->state[5];
  uint32_t g = ctx->state[6];
  uint32_t h = ctx->state[7];

  for (size_t i = 0; i < 64; ++i) {
    uint32_t s1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
    uint32_t ch = (e & f) ^ ((~e) & g);
    uint32_t t1 = h + s1 + ch + kK[i] + m[i];
    uint32_t s0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
    uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
    uint32_t t2 = s0 + maj;

    h = g;
    g = f;
    f = e;
    e = d + t1;
    d = c;
    c = b;
    b = a;
    a = t1 + t2;
  }

  ctx->state[0] += a;
  ctx->state[1] += b;
  ctx->state[2] += c;
  ctx->state[3] += d;
  ctx->state[4] += e;
  ctx->state[5] += f;
  ctx->state[6] += g;
  ctx->state[7] += h;
}

void sha256_init(Sha256Ctx* ctx) {
  ctx->state[0] = 0x6a09e667u;
  ctx->state[1] = 0xbb67ae85u;
  ctx->state[2] = 0x3c6ef372u;
  ctx->state[3] = 0xa54ff53au;
  ctx->state[4] = 0x510e527fu;
  ctx->state[5] = 0x9b05688cu;
  ctx->state[6] = 0x1f83d9abu;
  ctx->state[7] = 0x5be0cd19u;
  ctx->bitlen = 0;
  ctx->datalen = 0;
}

void sha256_update(Sha256Ctx* ctx, const uint8_t* data, size_t len) {
  for (size_t i = 0; i < len; ++i) {
    ctx->data[ctx->datalen++] = data[i];
    if (ctx->datalen == 64) {
      sha256_transform(ctx, ctx->data);
      ctx->bitlen += 512;
      ctx->datalen = 0;
    }
  }
}

void sha256_final(Sha256Ctx* ctx, uint8_t out[kSha256DigestSize]) {
  size_t i = ctx->datalen;
  if (ctx->datalen < 56) {
    ctx->data[i++] = 0x80;
    while (i < 56) ctx->data[i++] = 0x00;
  } else {
    ctx->data[i++] = 0x80;
    while (i < 64) ctx->data[i++] = 0x00;
    sha256_transform(ctx, ctx->data);
    std::memset(ctx->data, 0, 56);
  }

  ctx->bitlen += static_cast<uint64_t>(ctx->datalen) * 8u;
  for (size_t j = 0; j < 8; ++j) {
    ctx->data[63 - j] = static_cast<uint8_t>((ctx->bitlen >> (j * 8)) & 0xFFu);
  }
  sha256_transform(ctx, ctx->data);

  for (size_t j = 0; j < 8; ++j) {
    out[j * 4] = static_cast<uint8_t>((ctx->state[j] >> 24) & 0xFFu);
    out[j * 4 + 1] = static_cast<uint8_t>((ctx->state[j] >> 16) & 0xFFu);
    out[j * 4 + 2] = static_cast<uint8_t>((ctx->state[j] >> 8) & 0xFFu);
    out[j * 4 + 3] = static_cast<uint8_t>(ctx->state[j] & 0xFFu);
  }
}

void secure_zero(void* ptr, size_t len) {
  volatile uint8_t* p = static_cast<volatile uint8_t*>(ptr);
  for (size_t i = 0; i < len; ++i) {
    p[i] = 0;
  }
}

}  // namespace

void sha256(const uint8_t* data, size_t len, uint8_t out_digest[kSha256DigestSize]) {
  Sha256Ctx ctx;
  sha256_init(&ctx);
  if (len > 0) sha256_update(&ctx, data, len);
  sha256_final(&ctx, out_digest);
  secure_zero(&ctx, sizeof(ctx));
}

void hmac_sha256(const uint8_t* key,
                 size_t key_len,
                 const uint8_t* msg,
                 size_t msg_len,
                 uint8_t out_mac[kSha256DigestSize]) {
  uint8_t k_block[kSha256BlockSize] = {};
  if (key_len > kSha256BlockSize) {
    sha256(key, key_len, k_block);
  } else if (key_len > 0) {
    std::memcpy(k_block, key, key_len);
  }

  uint8_t ipad[kSha256BlockSize];
  uint8_t opad[kSha256BlockSize];
  for (size_t i = 0; i < kSha256BlockSize; ++i) {
    ipad[i] = static_cast<uint8_t>(k_block[i] ^ 0x36u);
    opad[i] = static_cast<uint8_t>(k_block[i] ^ 0x5cu);
  }

  uint8_t inner[kSha256DigestSize];
  Sha256Ctx ctx;
  sha256_init(&ctx);
  sha256_update(&ctx, ipad, kSha256BlockSize);
  if (msg_len > 0) sha256_update(&ctx, msg, msg_len);
  sha256_final(&ctx, inner);

  sha256_init(&ctx);
  sha256_update(&ctx, opad, kSha256BlockSize);
  sha256_update(&ctx, inner, kSha256DigestSize);
  sha256_final(&ctx, out_mac);

  secure_zero(k_block, sizeof(k_block));
  secure_zero(ipad, sizeof(ipad));
  secure_zero(opad, sizeof(opad));
  secure_zero(inner, sizeof(inner));
  secure_zero(&ctx, sizeof(ctx));
}

void pbkdf2_hmac_sha256(const uint8_t* password,
                        size_t password_len,
                        const uint8_t* salt,
                        size_t salt_len,
                        uint32_t iterations,
                        uint8_t* out_dk,
                        size_t dk_len) {
  if (iterations == 0 || dk_len == 0) return;

  // Precompute HMAC inner/outer padded states for the password to speed up inner loop.
  uint8_t k_block[kSha256BlockSize] = {};
  if (password_len > kSha256BlockSize) {
    sha256(password, password_len, k_block);
  } else if (password_len > 0) {
    std::memcpy(k_block, password, password_len);
  }
  uint8_t ipad[kSha256BlockSize];
  uint8_t opad[kSha256BlockSize];
  for (size_t i = 0; i < kSha256BlockSize; ++i) {
    ipad[i] = static_cast<uint8_t>(k_block[i] ^ 0x36u);
    opad[i] = static_cast<uint8_t>(k_block[i] ^ 0x5cu);
  }

  Sha256Ctx ipad_base;
  sha256_init(&ipad_base);
  sha256_update(&ipad_base, ipad, kSha256BlockSize);

  Sha256Ctx opad_base;
  sha256_init(&opad_base);
  sha256_update(&opad_base, opad, kSha256BlockSize);

  uint32_t block_index = 1;
  size_t offset = 0;
  uint8_t u[kSha256DigestSize];
  uint8_t t[kSha256DigestSize];
  uint8_t inner[kSha256DigestSize];

  while (offset < dk_len) {
    uint8_t idx_be[4] = {
        static_cast<uint8_t>((block_index >> 24) & 0xFFu),
        static_cast<uint8_t>((block_index >> 16) & 0xFFu),
        static_cast<uint8_t>((block_index >> 8) & 0xFFu),
        static_cast<uint8_t>(block_index & 0xFFu),
    };

    // U_1 = PRF(password, salt || INT_32_BE(i))
    Sha256Ctx ictx = ipad_base;
    if (salt_len > 0) sha256_update(&ictx, salt, salt_len);
    sha256_update(&ictx, idx_be, 4);
    sha256_final(&ictx, inner);

    Sha256Ctx octx = opad_base;
    sha256_update(&octx, inner, kSha256DigestSize);
    sha256_final(&octx, u);

    std::memcpy(t, u, kSha256DigestSize);

    for (uint32_t iter = 1; iter < iterations; ++iter) {
      ictx = ipad_base;
      sha256_update(&ictx, u, kSha256DigestSize);
      sha256_final(&ictx, inner);

      octx = opad_base;
      sha256_update(&octx, inner, kSha256DigestSize);
      sha256_final(&octx, u);

      for (size_t j = 0; j < kSha256DigestSize; ++j) {
        t[j] ^= u[j];
      }
    }

    size_t copy_len = dk_len - offset;
    if (copy_len > kSha256DigestSize) copy_len = kSha256DigestSize;
    std::memcpy(out_dk + offset, t, copy_len);
    offset += copy_len;
    ++block_index;
  }

  secure_zero(k_block, sizeof(k_block));
  secure_zero(ipad, sizeof(ipad));
  secure_zero(opad, sizeof(opad));
  secure_zero(&ipad_base, sizeof(ipad_base));
  secure_zero(&opad_base, sizeof(opad_base));
  secure_zero(u, sizeof(u));
  secure_zero(t, sizeof(t));
  secure_zero(inner, sizeof(inner));
}

bool constant_time_equal(const uint8_t* a, const uint8_t* b, size_t len) {
  volatile uint8_t diff = 0;
  for (size_t i = 0; i < len; ++i) {
    diff = static_cast<uint8_t>(diff | static_cast<uint8_t>(a[i] ^ b[i]));
  }
  return diff == 0;
}

}  // namespace morse_core::crypto
