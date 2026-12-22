// EH3D node - the signature of a firmware image uploaded from the panel: the `.sig` of the release is sent first, kept for a few minutes and used once, and the uploaded image is
// set to boot only when that signature, made with the key of the EH3D releases, covers it. A bench setting (off by default) lets an image without a signature in. Pure: tested on a
// computer. The same file in every node of the author that takes an upload.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
#pragma once
#include <cstdint>
#include <string>

#include "release_sig.hpp"
#include "semver.hpp"

namespace eh3d::upload_sig {

// How long a signature waits for its image (the image of a few MB takes a minute or so over Wi-Fi).
constexpr std::uint64_t kKeepMs = 10ULL * 60ULL * 1000ULL;

// The signature sent before the image. One at a time: a new one replaces the old one.
class Pending {
 public:
  // false (and nothing kept) for an empty text or one longer than any signature file.
  bool put(const std::string& text, std::uint64_t now_ms) {
    if (text.empty() || text.size() > release_sig::kMaxSignatureText) return false;
    text_ = text;
    at_ms_ = now_ms;
    return true;
  }
  // The signature for the image being installed, once: empty when none was sent or it waited too long.
  std::string take(std::uint64_t now_ms) {
    std::string out;
    if (!text_.empty() && now_ms >= at_ms_ && now_ms - at_ms_ <= kKeepMs) out = text_;
    text_.clear();
    return out;
  }
  bool waiting() const { return !text_.empty(); }

 private:
  std::string text_;
  std::uint64_t at_ms_ = 0;
};

// The verdict on an uploaded image: "" when it may be set to boot, otherwise the code the panel explains. A signature that was sent is always checked, also on a bench.
inline const char* judge(bool allow_unsigned, const std::string& signature, const std::uint8_t* sha512, const std::uint8_t* sha256,
                         const std::uint8_t key[32] = release_sig::kReleaseKey) {
  if (signature.empty()) return allow_unsigned ? "" : "upload_no_signature";
  return release_sig::check(signature, sha512, sha256, key) == release_sig::Verdict::Good ? "" : "upload_signature_bad";
}

// The verdict on the version of an image that is about to be set to boot (an upload or a change of slot): "" when it may be, "not_newer" when it is not newer than the one that runs. Going back
// to an older version, or setting the same one, is only for the bench setting (the same one that lets an unsigned image in, off by default), so a session of the panel cannot bring back a
// version whose faults are fixed. The installation from GitHub has the same rule.
inline const char* judge_version(bool bench, const std::string& image_version, const std::string& running_version) {
  if (bench) return "";
  return semver::is_newer(image_version, running_version) ? "" : "not_newer";
}
}  // namespace eh3d::upload_sig
