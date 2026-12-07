// EH3D-NODE-BUNGARD - the proof of the token on the control link, so the token never travels: the node sends a challenge, the program answers with an HMAC of it, and every later
// frame of the program is sealed with a key of that session and a counter. Pure: tested on a computer.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
//
//   node -> program   Challenge  payload: nonce (16 bytes, new for every connection)
//   program -> node   HelloMac   payload: HMAC-SHA256(token, "eh3d-bungard-hello" | nonce)                      (32 bytes)
//   session key       K = HMAC-SHA256(token, "eh3d-bungard-session" | nonce)
//   program -> node   Sealed     payload: counter (u32 LE, 1, 2, 3...) | type (1) | payload | tag (16 bytes)
//                     tag = the first 16 bytes of HMAC-SHA256(K, counter | type | payload)
// Somebody who listens to the network sees neither the token nor a frame he could send again: a frame with an old counter, another counter or a wrong tag is refused and the
// connection is closed. The replies of the node are not sealed (they tell the state of the machine and move nothing).
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "hmac_sha256.hpp"

namespace eh3d::bungard::link_auth {

constexpr std::size_t kNonceBytes = 16;
constexpr std::size_t kMacBytes = 32;
constexpr std::size_t kTagBytes = 16;
constexpr std::size_t kSealOverhead = 4 + 1 + kTagBytes;   // counter, type, tag
constexpr char kHelloLabel[] = "eh3d-bungard-hello";
constexpr char kSessionLabel[] = "eh3d-bungard-session";

using Nonce = std::array<std::uint8_t, kNonceBytes>;
using Key = hash::Digest;

inline std::string_view bytes(const std::uint8_t* data, std::size_t n) { return {reinterpret_cast<const char*>(data), n}; }

inline hash::Digest keyed(const std::string& token, const char* label, const Nonce& nonce) {
  std::string message(label);
  message.append(bytes(nonce.data(), nonce.size()));
  return hash::hmac_sha256(reinterpret_cast<const std::uint8_t*>(token.data()), token.size(), message);
}

// What the program sends in HelloMac.
inline hash::Digest hello_mac(const std::string& token, const Nonce& nonce) { return keyed(token, kHelloLabel, nonce); }
// The key the frames of this session are sealed with.
inline Key session_key(const std::string& token, const Nonce& nonce) { return keyed(token, kSessionLabel, nonce); }

// Compares two byte strings in a time that does not depend on where they differ.
inline bool same(const std::uint8_t* a, const std::uint8_t* b, std::size_t n) {
  unsigned diff = 0;
  for (std::size_t i = 0; i < n; ++i) diff |= static_cast<unsigned>(a[i] ^ b[i]);
  return diff == 0;
}

// The tag of a sealed frame: `head` is the counter, the type and the inner payload.
inline std::array<std::uint8_t, kTagBytes> tag(const Key& key, const std::uint8_t* head, std::size_t n) {
  const hash::Digest full = hash::hmac_sha256(key.data(), key.size(), bytes(head, n));
  std::array<std::uint8_t, kTagBytes> out{};
  for (std::size_t i = 0; i < kTagBytes; ++i) out[i] = full[i];
  return out;
}

// Seals a frame of the program (what a client does; the node only opens them). `out` must hold n + kSealOverhead bytes; returns the size written.
inline std::size_t seal(const Key& key, std::uint32_t counter, std::uint8_t type, const std::uint8_t* payload, std::size_t n, std::uint8_t* out) {
  for (int i = 0; i < 4; ++i) out[i] = static_cast<std::uint8_t>(counter >> (8 * i));
  out[4] = type;
  for (std::size_t i = 0; i < n; ++i) out[5 + i] = payload[i];
  const auto t = tag(key, out, 5 + n);
  for (std::size_t i = 0; i < kTagBytes; ++i) out[5 + n + i] = t[i];
  return 5 + n + kTagBytes;
}

// Opens a sealed payload: true, with the type and where the inner payload starts and how long it is, only when the counter is `expected` and the tag is right.
inline bool open(const Key& key, std::uint32_t expected, const std::uint8_t* payload, std::size_t n, std::uint8_t& type, std::size_t& inner_at, std::size_t& inner_n) {
  if (n < kSealOverhead) return false;
  const std::uint32_t counter = static_cast<std::uint32_t>(payload[0]) | (static_cast<std::uint32_t>(payload[1]) << 8) | (static_cast<std::uint32_t>(payload[2]) << 16) |
                                (static_cast<std::uint32_t>(payload[3]) << 24);
  const auto t = tag(key, payload, n - kTagBytes);
  if (!same(t.data(), payload + n - kTagBytes, kTagBytes) || counter != expected) return false;
  type = payload[4];
  inner_at = 5;
  inner_n = n - kSealOverhead;
  return true;
}

}  // namespace eh3d::bungard::link_auth
