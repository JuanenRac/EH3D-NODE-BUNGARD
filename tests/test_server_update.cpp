// =============================================================================
// EH3D node - tests/test_server_update.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The update sent by EH3D-SERVER (core/server_update.hpp) against a twin of the node on a computer: the flash slot is an array, the images are signed with a key made for this
// test only, and the board mark is read from the image as the firmware does. Nothing here has run on a board.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../core/board_mark.hpp"
#include "../core/server_update.hpp"
#include "../core/upload_sig.hpp"

using namespace eh3d;
namespace su = eh3d::server_update;

static int g_failures = 0;
#define CHECK(x)                                                        \
  do {                                                                  \
    if (!(x)) {                                                         \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x);          \
      ++g_failures;                                                     \
    }                                                                   \
  } while (0)

// a throwaway key and the signatures, by ssh-keygen -Y sign -n eh3d-release, of the three images made by make_image()
static const std::uint8_t kTestKey[32] = {0x50, 0x23, 0x59, 0x4f, 0x4f, 0x9d, 0xb0, 0x94, 0x9b, 0x29, 0xd9, 0xc3, 0x1d, 0x4f, 0x9e, 0x52,
                                          0xa8, 0xf7, 0x69, 0xf4, 0xde, 0x3d, 0xd0, 0x54, 0x44, 0x23, 0x07, 0x90, 0x22, 0xe6, 0x02, 0x40};
static const char* kSignatureS3Eth =
    "-----BEGIN SSH SIGNATURE-----\n"
    "U1NIU0lHAAAAAQAAADMAAAALc3NoLWVkMjU1MTkAAAAgUCNZT0+dsJSbKdnDHU+eUqj3af\n"
    "TePdBURCMHkCLmAkAAAAAMZWgzZC1yZWxlYXNlAAAAAAAAAAZzaGE1MTIAAABTAAAAC3Nz\n"
    "aC1lZDI1NTE5AAAAQOOb8tkYpxzLVyxYEaCVOiSifwCVngWijlJ2qkwG4oI1DvMFyI9lq3\n"
    "3IqnwPydiehJ2Q8EgAVgsXEvj0dC/IXwY=\n"
    "-----END SSH SIGNATURE-----\n";
static const char* kSignatureS3Wifi =
    "-----BEGIN SSH SIGNATURE-----\n"
    "U1NIU0lHAAAAAQAAADMAAAALc3NoLWVkMjU1MTkAAAAgUCNZT0+dsJSbKdnDHU+eUqj3af\n"
    "TePdBURCMHkCLmAkAAAAAMZWgzZC1yZWxlYXNlAAAAAAAAAAZzaGE1MTIAAABTAAAAC3Nz\n"
    "aC1lZDI1NTE5AAAAQGXS9w7F9+boWIhvYMjQ5RmKoFfwklfv2jyALlULxRe/GU2Tl0+x/T\n"
    "ls4XVCHOnmS+BU6yOu2DxLBK8p3HCx3w8=\n"
    "-----END SSH SIGNATURE-----\n";
static const char* kSignatureNoMark =
    "-----BEGIN SSH SIGNATURE-----\n"
    "U1NIU0lHAAAAAQAAADMAAAALc3NoLWVkMjU1MTkAAAAgUCNZT0+dsJSbKdnDHU+eUqj3af\n"
    "TePdBURCMHkCLmAkAAAAAMZWgzZC1yZWxlYXNlAAAAAAAAAAZzaGE1MTIAAABTAAAAC3Nz\n"
    "aC1lZDI1NTE5AAAAQMLOcFfo/ZUAopmJGRWPOi3hgd7TWjq/UZJzaOY3MXmQAy0ER4wN7H\n"
    "CvR6Edwo+ajn8PgfzCrle0BDNvXEgVXwc=\n"
    "-----END SSH SIGNATURE-----\n";

static const char* const kProduct = "eh3d_node_bungard";
// HMAC-SHA256 computed outside this program (Python) over the same eight lines
static const char* const kVector = "7df5a1907bef087c3cd715826e64eb36485a2d021715ad7639f706a248c9052b";

static std::string key_text() {
  std::string k;
  for (int i = 0; i < 4; ++i) k += "0123456789abcdef";
  return k;
}

static std::vector<std::uint8_t> make_image(const std::string& board) {
  std::vector<std::uint8_t> image(su::kMinImage);
  for (std::size_t i = 0; i < image.size(); ++i) image[i] = static_cast<std::uint8_t>((i * 31 + 7) & 0xFF);
  image[0] = 0xE9;
  if (board.empty()) return image;   // an image that names no board
  const std::string mark = "EH3D-BOARD-MARK:" + board;
  std::memcpy(&image[200], mark.c_str(), mark.size() + 1);
  return image;
}

struct Node {
  bool on = true;
  std::string the_key = key_text();
  bool moving = false, writing = false, claimed = false, braked = false;
  int wrong = 0, erased = 0, aborted = 0;
  bool bootable = false;
  bool begin_fails = false;
  std::size_t write_fails_after = std::string::npos;
  std::uint64_t clock = 1000;
  std::string body;
  std::size_t at = 0, cut_at = std::string::npos, silent_at = std::string::npos;
  std::vector<std::uint8_t> slot;
  std::string image_version = "0.3.0";
  hash::Sha256 hasher;
  int move_after_claim = 0;
  su::Nonces nonces;

  bool take_nonce(const std::string& nonce) { return nonces.take(nonce, clock); }
  bool enabled() const { return on; }
  std::string key() const { return the_key; }
  const char* product() const { return kProduct; }
  const char* board() const { return "s3-eth"; }
  std::string running_version() const { return "0.2.0"; }
  std::size_t max_image() const { return 0x2E0000; }
  bool machine_busy() const { return moving || (claimed && move_after_claim != 0); }
  bool writer_busy() const { return writing; }
  bool claim_writer() { claimed = true; return true; }
  void release_writer() { claimed = false; }
  bool brake_allows() const { return !braked && wrong < 5; }
  void wrong_proof() { ++wrong; }
  std::uint64_t now_ms() const { return clock; }
  int read(std::uint8_t* to, std::size_t want) {
    if (at >= cut_at) return -1;
    if (at >= silent_at) { clock += 1000; return 0; }
    const std::size_t end = std::min(std::min(cut_at, silent_at), body.size());
    const std::size_t n = std::min(want, end - at);
    if (n == 0) return -1;
    std::memcpy(to, body.data() + at, n);
    at += n;
    return static_cast<int>(n);
  }
  void hash_body(const std::uint8_t* data, std::size_t n) { hasher.update(data, n); }
  std::string body_hash() { return hash::to_hex(hasher.finish()); }
  su::Answer slot_begin(std::size_t) {
    if (begin_fails) return {500, "ota_begin"};
    ++erased;
    slot.clear();
    return {};
  }
  bool slot_write(const std::uint8_t* data, std::size_t n) {
    if (slot.size() >= write_fails_after) return false;
    slot.insert(slot.end(), data, data + n);
    return true;
  }
  void slot_abort() { ++aborted; slot.clear(); }
  su::Answer slot_accept(const std::string& signature, const std::string& version) {
    std::uint8_t sha512[64];
    ed25519::sha512(slot.data(), slot.size(), sha512);
    if (*upload_sig::judge(false, signature, sha512, nullptr, kTestKey) != '\0') return {422, "upload_signature_bad"};
    boardmark::Scanner scan;
    scan.feed(slot.data(), slot.size());
    scan.end();
    if (!boardmark::accept(boardmark::verdict(scan, board()))) return {422, "wrong_firmware"};
    if (image_version != version) return {422, "version_mismatch"};
    if (*upload_sig::judge_version(false, image_version, running_version()) != '\0') return {409, "not_newer"};
    bootable = true;
    return {};
  }
};

struct Sent {
  su::Request request;
  std::string body;
};

// What the server sends: the signature text and the image, and the proof made with `key` and `nonce`.
static Sent sent(const std::string& nonce, const std::string& signature, const std::vector<std::uint8_t>& image, const std::string& version = "0.3.0",
                 const std::string& key = key_text(), const std::string& board = "s3-eth") {
  Sent s;
  s.body = signature + std::string(image.begin(), image.end());
  s.request.content_length = s.body.size();
  s.request.nonce = nonce;
  s.request.version = version;
  s.request.signature_bytes = std::to_string(signature.size());
  s.request.sha256 = hash::to_hex(hash::sha256(s.body));
  s.request.mac = su::proof(key, nonce, kProduct, board, version, signature.size(), image.size(), s.request.sha256);
  return s;
}

static su::Answer run(Node& node, const Sent& s) {
  std::vector<std::uint8_t> chunk(2048);
  node.body = s.body;
  node.at = 0;
  node.hasher.reset();
  return su::install(node, s.request, chunk.data(), chunk.size());
}

static bool is(const su::Answer& a, int code, const char* word) { return a.code == code && std::string(a.error) == word; }

static const char* const kNonce = "00112233445566778899aabbccddeeff";

static void the_proof_matches_the_one_of_the_contract() {
  CHECK(su::proof(key_text(), kNonce, kProduct, "s3-eth", "0.3.0", 300, 102400, "abababababababababababababababababababababababababababababababab") == kVector);
  CHECK(su::valid_key(key_text()));
  CHECK(!su::valid_key(""));
  CHECK(!su::valid_key(key_text().substr(1)));
  CHECK(!su::valid_key(std::string(64, 'A')));
  CHECK(!su::valid_key(std::string(64, 'g')));
}

static void a_nonce_is_good_once_and_for_a_minute() {
  su::Nonces n;
  n.put("a", 0);
  CHECK(n.take("a", 100));
  CHECK(!n.take("a", 100));
  n.put("b", 0);
  CHECK(!n.take("b", su::kNonceMs + 1));
  CHECK(!n.take("", 0));
  for (const char* x : {"1", "2", "3", "4", "5"}) n.put(x, 0);
  CHECK(!n.take("1", 0));   // only four are kept
  CHECK(n.take("5", 0));
}

static void a_good_request_is_installed() {
  Node node;
  node.nonces.put(kNonce, node.clock);
  const su::Answer a = run(node, sent(kNonce, kSignatureS3Eth, make_image("s3-eth")));
  CHECK(a.ok());
  CHECK(node.bootable);
  CHECK(node.slot == make_image("s3-eth"));
  CHECK(!node.claimed);
}

static void with_the_setting_off_or_no_key_everything_is_refused() {
  const Sent s = sent(kNonce, kSignatureS3Eth, make_image("s3-eth"));
  for (int which = 0; which < 3; ++which) {
    Node node;
    node.nonces.put(kNonce, node.clock);
    if (which == 0) node.on = false;
    if (which == 1) node.the_key.clear();
    if (which == 2) node.the_key = "short";
    CHECK(is(run(node, s), 409, "server_update_off"));
    CHECK(node.erased == 0 && node.at == 0);
  }
}

static void a_move_or_another_writer_refuses_it() {
  const Sent s = sent(kNonce, kSignatureS3Eth, make_image("s3-eth"));
  {
    Node node;
    node.nonces.put(kNonce, node.clock);
    node.moving = true;
    CHECK(is(run(node, s), 409, "machine_armed"));
    CHECK(node.erased == 0);
  }
  {
    Node node;
    node.nonces.put(kNonce, node.clock);
    node.writing = true;
    CHECK(is(run(node, s), 409, "ota_busy"));
    CHECK(node.erased == 0);
  }
  {
    Node node;
    node.nonces.put(kNonce, node.clock);
    node.move_after_claim = 1;   // the machine was armed between the first look and the claim
    CHECK(is(run(node, s), 409, "machine_armed"));
    CHECK(node.erased == 0 && !node.claimed);
  }
}

static void a_wrong_proof_is_refused_before_the_flash_and_counts() {
  const std::vector<std::uint8_t> image = make_image("s3-eth");
  Node node;
  node.nonces.put(kNonce, node.clock);
  CHECK(is(run(node, sent(kNonce, kSignatureS3Eth, image, "0.3.0", std::string(64, 'f'))), 401, "bad_proof"));
  CHECK(node.wrong == 1 && node.erased == 0);
  CHECK(is(run(node, sent(kNonce, kSignatureS3Eth, image)), 401, "bad_proof"));   // the nonce was used up
  CHECK(is(run(node, sent("unknown", kSignatureS3Eth, image)), 401, "bad_proof"));
  node.nonces.put(kNonce, node.clock);
  node.clock += su::kNonceMs + 1;
  CHECK(is(run(node, sent(kNonce, kSignatureS3Eth, image)), 401, "bad_proof"));
  node.nonces.put(kNonce, node.clock);
  CHECK(is(run(node, sent(kNonce, kSignatureS3Eth, image, "0.3.0", key_text(), "s3-wifi")), 401, "bad_proof"));   // a proof made for another board
  CHECK(node.wrong == 5 && node.erased == 0);
  node.nonces.put(kNonce, node.clock);
  CHECK(is(run(node, sent(kNonce, kSignatureS3Eth, image)), 429, "too_many_attempts"));
  CHECK(node.erased == 0 && !node.bootable);
}

static void a_changed_header_breaks_the_proof() {
  const Sent good = sent(kNonce, kSignatureS3Eth, make_image("s3-eth"));
  for (int which = 0; which < 6; ++which) {
    Sent s = good;
    if (which == 0) s.request.version = "0.4.0";
    if (which == 1) s.request.signature_bytes = "10";
    if (which == 2) s.request.signature_bytes = "";
    if (which == 3) s.request.sha256 = std::string(64, '0');
    if (which == 4) s.request.mac.clear();
    if (which == 5) s.request.content_length -= 1;
    Node node;
    node.nonces.put(kNonce, node.clock);
    CHECK(is(run(node, s), 401, "bad_proof"));
    CHECK(node.erased == 0);
  }
}

static void sizes_and_versions_are_refused_before_the_flash() {
  Node node;
  const std::vector<std::uint8_t> image = make_image("s3-eth");
  node.nonces.put(kNonce, node.clock);
  CHECK(is(run(node, sent(kNonce, "", image)), 422, "bad_signature_file"));
  node.nonces.put(kNonce, node.clock);
  CHECK(is(run(node, sent(kNonce, std::string(2049, 'x'), image)), 422, "bad_signature_file"));
  node.nonces.put(kNonce, node.clock);
  CHECK(is(run(node, sent(kNonce, "not a signature", image)), 422, "bad_signature_file"));
  node.nonces.put(kNonce, node.clock);
  CHECK(is(run(node, sent(kNonce, kSignatureS3Eth, std::vector<std::uint8_t>(1000, 0xE9))), 413, "bad_size"));
  for (const char* version : {"0.2.0", "0.1.9"}) {
    node.nonces.put(kNonce, node.clock);
    CHECK(is(run(node, sent(kNonce, kSignatureS3Eth, image, version)), 409, "not_newer"));
  }
  CHECK(node.erased == 0 && !node.bootable && !node.claimed);
}

static void an_image_that_fails_a_check_is_never_set_to_boot() {
  const std::vector<std::uint8_t> image = make_image("s3-eth");
  auto refused = [](const Sent& s, int code, const char* word, const char* image_version = "0.3.0") {
    Node node;
    node.nonces.put(kNonce, node.clock);
    node.image_version = image_version;
    CHECK(is(run(node, s), code, word));
    CHECK(!node.bootable && node.slot.empty() && !node.claimed);
    CHECK(node.aborted == node.erased);
  };
  std::vector<std::uint8_t> changed = image;
  changed[5000] ^= 1;
  refused(sent(kNonce, kSignatureS3Eth, changed), 422, "upload_signature_bad");
  refused(sent(kNonce, kSignatureS3Wifi, image), 422, "upload_signature_bad");
  refused(sent(kNonce, kSignatureS3Wifi, make_image("s3-wifi")), 422, "wrong_firmware");
  refused(sent(kNonce, kSignatureS3Eth, image), 422, "version_mismatch", "0.3.1");
  std::vector<std::uint8_t> not_firmware = image;
  not_firmware[0] = 0;
  refused(sent(kNonce, kSignatureS3Eth, not_firmware), 422, "not_firmware");
  Sent other_bytes = sent(kNonce, kSignatureS3Eth, image);
  other_bytes.body[other_bytes.body.size() - 1] ^= 1;   // what arrives is not what was hashed
  refused(other_bytes, 422, "bad_hash");
}

static void a_cut_or_silent_connection_leaves_the_node_as_it_was() {
  const Sent s = sent(kNonce, kSignatureS3Eth, make_image("s3-eth"));
  for (const std::size_t where : {std::size_t{10}, s.body.size() / 2}) {
    for (int silent = 0; silent < 2; ++silent) {
      Node node;
      node.nonces.put(kNonce, node.clock);
      (silent != 0 ? node.silent_at : node.cut_at) = where;
      const su::Answer a = run(node, s);
      CHECK(silent != 0 ? is(a, 408, "upload_stalled") : is(a, 400, "upload_interrupted"));
      CHECK(!node.bootable && node.slot.empty() && !node.claimed);
    }
  }
}

static void an_image_that_names_no_board_is_refused_although_it_is_signed() {
  Node node;
  node.nonces.put(kNonce, node.clock);
  CHECK(is(run(node, sent(kNonce, kSignatureNoMark, make_image(""))), 422, "wrong_firmware"));
  CHECK(!node.bootable && node.slot.empty() && !node.claimed);
  CHECK(node.erased == 1 && node.aborted == 1);
}

static void a_flash_that_fails_leaves_nothing_to_boot() {
  const Sent s = sent(kNonce, kSignatureS3Eth, make_image("s3-eth"));
  {
    Node node;
    node.nonces.put(kNonce, node.clock);
    node.begin_fails = true;
    CHECK(is(run(node, s), 500, "ota_begin"));
    CHECK(!node.bootable && node.slot.empty() && !node.claimed && node.aborted == 0);
  }
  for (const std::size_t after : {std::size_t{0}, std::size_t{50 * 1024}}) {
    Node node;
    node.nonces.put(kNonce, node.clock);
    node.write_fails_after = after;
    CHECK(is(run(node, s), 500, "ota_write"));
    CHECK(!node.bootable && node.slot.empty() && !node.claimed && node.aborted == 1);
  }
}

static void after_a_cut_the_next_request_installs() {
  const std::vector<std::uint8_t> image = make_image("s3-eth");
  const Sent first = sent(kNonce, kSignatureS3Eth, image);
  Node node;
  for (const std::size_t where : {std::size_t{0}, std::string(kSignatureS3Eth).size(), first.body.size() - 1}) {
    node.nonces.put(kNonce, node.clock);
    node.cut_at = where;
    CHECK(is(run(node, first), 400, "upload_interrupted"));
    CHECK(!node.bootable && node.slot.empty() && !node.claimed);
  }
  CHECK(is(run(node, first), 401, "bad_proof"));   // the nonce of the cut request is used up: the server asks for a new one
  node.cut_at = std::string::npos;
  node.nonces.put(kNonce, node.clock);
  CHECK(run(node, first).ok());
  CHECK(node.bootable && node.slot == image);
}

// The rule of the shared base that names the two routes of the update. This node does not ask it: in https mode none of the two answers over plain HTTP.
static void the_shared_rule_names_exactly_the_two_update_routes() {
  CHECK(su::plain_http_serves("/api/v1/server-update", true));
  CHECK(su::plain_http_serves("/api/v1/server-update/image", true));
  CHECK(su::plain_http_serves("/api/v1/server-update?x=1", true));
  CHECK(!su::plain_http_serves("/api/v1/server-update", false));
  CHECK(!su::plain_http_serves("/api/v1/server-update/image", false));
  CHECK(!su::plain_http_serves("/api/v1/server-updates", true));
  CHECK(!su::plain_http_serves("/api/v1/server-update/", true));
  CHECK(!su::plain_http_serves("/api/v1/server-update/image/x", true));
  CHECK(!su::plain_http_serves("/api/v1/session?/api/v1/server-update", true));
}

int main() {
  the_proof_matches_the_one_of_the_contract();
  a_nonce_is_good_once_and_for_a_minute();
  a_good_request_is_installed();
  with_the_setting_off_or_no_key_everything_is_refused();
  a_move_or_another_writer_refuses_it();
  a_wrong_proof_is_refused_before_the_flash_and_counts();
  a_changed_header_breaks_the_proof();
  sizes_and_versions_are_refused_before_the_flash();
  an_image_that_fails_a_check_is_never_set_to_boot();
  a_cut_or_silent_connection_leaves_the_node_as_it_was();
  an_image_that_names_no_board_is_refused_although_it_is_signed();
  a_flash_that_fails_leaves_nothing_to_boot();
  after_a_cut_the_next_request_installs();
  the_shared_rule_names_exactly_the_two_update_routes();
  if (g_failures != 0) return 1;
  std::printf("server update: all checks passed\n");
  return 0;
}
