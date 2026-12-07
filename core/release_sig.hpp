// EH3D-NODE-BUNGARD - the signature of a firmware image of the releases: the `<image>.sig` that is published next to each file, made with the key of the EH3D releases
// (OpenSSH, ED25519, namespace `eh3d-release`; docs of EH3D-DOCS, RELEASE_KEY.md). Pure: tested on a computer.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
//
// The `.sig` file is an armored OpenSSH signature (SSHSIG): the public key that signed, the namespace, the hash of the message (sha512 or sha256) and the Ed25519 signature of
//   "SSHSIG" | string(namespace) | string(reserved) | string(hash algorithm) | string(hash of the image)
// where string(x) is a 32-bit big-endian length followed by x. The node hashes the image while it downloads it, rebuilds that text and checks the signature with the key below: a release
// whose files somebody changed on GitHub, without the private key, is refused. The private key never leaves its owner's computer.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "ed25519_verify.hpp"

namespace eh3d::release_sig {

// The public key of the EH3D releases (`ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAAILidTpyj1I0Eegn/A2tt+ATI9kbY74PhtPxKbQfszYHl`, SHA256:yUsqDokXpCjmjnMQZIe1rTF3a7xAejiP9KhRLI5hqKo).
constexpr std::uint8_t kReleaseKey[32] = {0xb8, 0x9d, 0x4e, 0x9c, 0xa3, 0xd4, 0x8d, 0x04, 0x7a, 0x09, 0xff, 0x03, 0x6b, 0x6d, 0xf8, 0x04,
                                          0xc8, 0xf6, 0x46, 0xd8, 0xef, 0x83, 0xe1, 0xb4, 0xfc, 0x4a, 0x6d, 0x07, 0xec, 0xcd, 0x81, 0xe5};
constexpr char kNamespace[] = "eh3d-release";
// A `.sig` file is a few hundred bytes; more is not one.
constexpr std::size_t kMaxSignatureText = 2048;

struct Signature {
  std::uint8_t public_key[32] = {};
  std::string name_space, reserved, hash_algorithm;
  std::uint8_t signature[64] = {};
};

namespace detail {
inline int b64(char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '+') return 62;
  if (c == '/') return 63;
  return -1;
}

// The bytes of the base64 between the armor lines; false when a character is not base64 or the padding is wrong.
inline bool unarmor(const std::string& text, std::vector<std::uint8_t>& out) {
  static const char kBegin[] = "-----BEGIN SSH SIGNATURE-----", kEnd[] = "-----END SSH SIGNATURE-----";
  if (text.size() > kMaxSignatureText) return false;
  const std::size_t begin = text.find(kBegin);
  const std::size_t end = text.find(kEnd);
  if (begin == std::string::npos || end == std::string::npos || end < begin) return false;
  std::uint32_t buffer = 0;
  int bits = 0, padding = 0;
  out.clear();
  for (std::size_t i = begin + sizeof kBegin - 1; i < end; ++i) {
    const char c = text[i];
    if (c == '\r' || c == '\n' || c == ' ' || c == '\t') continue;
    if (c == '=') { ++padding; continue; }
    if (padding != 0) return false;   // nothing but padding after padding
    const int v = b64(c);
    if (v < 0) return false;
    buffer = (buffer << 6) | static_cast<std::uint32_t>(v);
    bits += 6;
    if (bits >= 8) { bits -= 8; out.push_back(static_cast<std::uint8_t>(buffer >> bits)); }
  }
  return padding <= 2 && !out.empty();
}

// Reads an SSH string (u32 big-endian length, then the bytes) at `at`; false when it runs past the end.
inline bool string_at(const std::vector<std::uint8_t>& blob, std::size_t& at, std::string& out) {
  if (blob.size() < at + 4) return false;
  const std::size_t n = (static_cast<std::size_t>(blob[at]) << 24) | (static_cast<std::size_t>(blob[at + 1]) << 16) | (static_cast<std::size_t>(blob[at + 2]) << 8) | blob[at + 3];
  at += 4;
  if (n > blob.size() - at) return false;
  out.assign(reinterpret_cast<const char*>(blob.data() + at), n);
  at += n;
  return true;
}

inline void put_string(std::vector<std::uint8_t>& out, const std::uint8_t* data, std::size_t n) {
  for (int shift = 24; shift >= 0; shift -= 8) out.push_back(static_cast<std::uint8_t>(n >> shift));
  out.insert(out.end(), data, data + n);
}
inline void put_string(std::vector<std::uint8_t>& out, const std::string& s) { put_string(out, reinterpret_cast<const std::uint8_t*>(s.data()), s.size()); }

// An SSH key or signature blob "ssh-ed25519" | string(32 or 64 bytes).
inline bool ed25519_blob(const std::string& blob, std::size_t size, std::uint8_t* out) {
  const std::vector<std::uint8_t> bytes(blob.begin(), blob.end());
  std::size_t at = 0;
  std::string kind, value;
  if (!string_at(bytes, at, kind) || kind != "ssh-ed25519" || !string_at(bytes, at, value) || value.size() != size || at != bytes.size()) return false;
  std::memcpy(out, value.data(), size);
  return true;
}
}  // namespace detail

// Reads an armored SSHSIG; false for anything that is not one signed with an Ed25519 key.
inline bool parse(const std::string& text, Signature& out) {
  std::vector<std::uint8_t> blob;
  if (!detail::unarmor(text, blob) || blob.size() < 10 || std::memcmp(blob.data(), "SSHSIG", 6) != 0) return false;
  if (blob[6] != 0 || blob[7] != 0 || blob[8] != 0 || blob[9] != 1) return false;   // version 1
  std::size_t at = 10;
  std::string key, signature;
  if (!detail::string_at(blob, at, key) || !detail::string_at(blob, at, out.name_space) || !detail::string_at(blob, at, out.reserved) ||
      !detail::string_at(blob, at, out.hash_algorithm) || !detail::string_at(blob, at, signature) || at != blob.size()) return false;
  return detail::ed25519_blob(key, 32, out.public_key) && detail::ed25519_blob(signature, 64, out.signature);
}

// What the Ed25519 signature covers, for this hash of the message.
inline std::vector<std::uint8_t> signed_data(const Signature& s, const std::uint8_t* digest, std::size_t digest_size) {
  std::vector<std::uint8_t> out = {'S', 'S', 'H', 'S', 'I', 'G'};
  detail::put_string(out, s.name_space);
  detail::put_string(out, s.reserved);
  detail::put_string(out, s.hash_algorithm);
  detail::put_string(out, digest, digest_size);
  return out;
}

enum class Verdict { Good, NotASignature, OtherKey, OtherNamespace, OtherHash, Bad };

// Checks `text` (the `.sig` file) against the hashes of the image (SHA-512 and SHA-256, either may be null when not computed) and `key` (the key of the releases on a node; a test key in
// the tests). Only a signature made by that key, in the namespace of the releases, over one of the two hashes, is Good.
inline Verdict check(const std::string& text, const std::uint8_t* sha512, const std::uint8_t* sha256, const std::uint8_t key[32] = kReleaseKey) {
  Signature s;
  if (!parse(text, s)) return Verdict::NotASignature;
  if (std::memcmp(s.public_key, key, 32) != 0) return Verdict::OtherKey;
  if (s.name_space != kNamespace) return Verdict::OtherNamespace;
  const std::uint8_t* digest = nullptr;
  std::size_t size = 0;
  if (s.hash_algorithm == "sha512" && sha512 != nullptr) { digest = sha512; size = 64; }
  else if (s.hash_algorithm == "sha256" && sha256 != nullptr) { digest = sha256; size = 32; }
  if (digest == nullptr) return Verdict::OtherHash;
  const std::vector<std::uint8_t> data = signed_data(s, digest, size);
  return ed25519::verify(s.signature, data.data(), data.size(), key) ? Verdict::Good : Verdict::Bad;
}

// The code a refusal is reported with (the panel and the log show it).
inline const char* error_code(Verdict v) {
  switch (v) {
    case Verdict::Good: return "";
    case Verdict::NotASignature: return "bad_signature_file";
    case Verdict::OtherKey: return "signature_other_key";
    case Verdict::OtherNamespace: case Verdict::OtherHash: case Verdict::Bad: return "signature_invalid";
  }
  return "signature_invalid";
}

}  // namespace eh3d::release_sig
