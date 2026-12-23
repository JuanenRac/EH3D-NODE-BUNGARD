// =============================================================================
// EH3D-NODE-BUNGARD - tests/test_release.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-BUNGARD - host tests of the update from GitHub: which file of a release is this board's image, which addresses may be downloaded from, and which versions are newer.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "../core/body_read.hpp"
#include "../core/json.hpp"
#include "../core/ota_slot.hpp"
#include "../core/release_assets.hpp"
#include "../core/release_sig.hpp"
#include "../core/upload_sig.hpp"
#include "../core/semver.hpp"

static int failures = 0;
static int checks = 0;
#define CHECK(condition)                                                \
  do {                                                                  \
    ++checks;                                                           \
    if (!(condition)) {                                                 \
      ++failures;                                                       \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #condition);  \
    }                                                                   \
  } while (0)

using namespace eh3d;

static const char* kRepo = "JuanenRac/EH3D-NODE-BUNGARD";
static const std::string kBase = "https://github.com/JuanenRac/EH3D-NODE-BUNGARD/releases/download/v0.0.4/";

static std::string asset(const std::string& name) { return "{\"name\":\"" + name + "\",\"browser_download_url\":\"" + kBase + name + "\"}"; }

static void official_addresses() {
  CHECK(release::is_official_url(kBase + "eh3d-node-bungard-0.0.4-s3-eth-app.bin", kRepo));
  CHECK(!release::is_official_url("https://github.com/Someone/EH3D-NODE-BUNGARD/releases/download/v1/x.bin", kRepo));
  CHECK(!release::is_official_url("http://github.com/JuanenRac/EH3D-NODE-BUNGARD/releases/download/v0.0.4/x.bin", kRepo));
  CHECK(!release::is_official_url(kBase + "a/b.bin", kRepo));           // one tag and one file, nothing deeper
  CHECK(!release::is_official_url(kBase + "x.bin?evil=1", kRepo));
  CHECK(!release::is_official_url(kBase + "..%2f.bin", kRepo));
  CHECK(!release::is_official_url(kBase + "x@y.bin", kRepo));
  CHECK(!release::is_official_url(kBase, kRepo));
  CHECK(!release::is_official_url(kBase + "x.bin", ""));
}

static void picking_the_image() {
  // a release with both boards, the complete image, the checksums and the image of another node of the family
  const std::string doc = "{\"assets\":[" + asset("eh3d-node-bungard-0.0.4-s3-eth-app.bin") + "," + asset("eh3d-node-bungard-0.0.4-s3-eth-app.bin.sha256") + "," + asset("eh3d-node-bungard-0.0.4-s3-eth-complete.bin") + "," +
                          asset("eh3d-node-bungard-0.0.4-s3-wifi-app.bin") + "," + asset("eh3d-node-bungard-0.0.4-s3-wifi-app.bin.sha256") + "," + asset("eh3d-node-bungard-aux-0.0.1-s3-eth-app.bin") + "," +
                          asset("eh3d-node-bungard-aux-0.0.1-s3-eth-app.bin.sha256") + "]}";
  json::Value release;
  CHECK(json::parse(doc, release));
  const json::Value* assets = release.get("assets");
  release::Picked eth = release::pick(assets, "eh3d-node-bungard", "s3-eth");
  CHECK(eth.image_url == kBase + "eh3d-node-bungard-0.0.4-s3-eth-app.bin" && eth.checksum_url == kBase + "eh3d-node-bungard-0.0.4-s3-eth-app.bin.sha256");
  release::Picked wifi = release::pick(assets, "eh3d-node-bungard", "s3-wifi");
  CHECK(wifi.image_url == kBase + "eh3d-node-bungard-0.0.4-s3-wifi-app.bin");
  // the node of the drill head takes its own image and never the one of the machine node
  release::Picked aux = release::pick(assets, "eh3d-node-bungard-aux", "s3-eth");
  CHECK(aux.image_url == kBase + "eh3d-node-bungard-aux-0.0.1-s3-eth-app.bin" && aux.checksum_url == kBase + "eh3d-node-bungard-aux-0.0.1-s3-eth-app.bin.sha256");
  // a board that has no image in the release, or no assets at all
  CHECK(release::pick(assets, "eh3d-node-bungard", "p4").image_url.empty());
  CHECK(release::pick(nullptr, "eh3d-node-bungard", "s3-eth").image_url.empty());
  json::Value empty;
  CHECK(json::parse("{\"assets\":[]}", empty) && release::pick(empty.get("assets"), "eh3d-node-bungard", "s3-eth").image_url.empty());
  // the machine node does not take the image of the drill head even when it is the only one there
  json::Value only_aux;
  CHECK(json::parse("{\"assets\":[" + asset("eh3d-node-bungard-aux-0.0.1-s3-eth-app.bin") + "]}", only_aux));
  CHECK(release::pick(only_aux.get("assets"), "eh3d-node-bungard", "s3-eth").image_url.empty());
  // the image without its checksum is found, and the node will refuse it for that
  json::Value no_sum;
  CHECK(json::parse("{\"assets\":[" + asset("eh3d-node-bungard-0.0.4-s3-eth-app.bin") + "]}", no_sum));
  release::Picked bare = release::pick(no_sum.get("assets"), "eh3d-node-bungard", "s3-eth");
  CHECK(!bare.image_url.empty() && bare.checksum_url.empty());
}

static void buffers_and_errors() {
  CHECK(release::header_buffer_size(0) == release::kHeaderBufferInternal);
  CHECK(release::header_buffer_size(100000) == release::kHeaderBufferExternal);
  CHECK(release::fetch_error("http_404") == "http_404" && release::fetch_error("too_large") == "checksum_too_large" && release::fetch_error("connect_failed") == "checksum_unreachable");
}

static void versions() {
  CHECK(semver::is_newer("0.0.4", "0.0.3") && semver::is_newer("v0.1.0", "0.0.9") && semver::is_newer("0.8.0.1", "0.8.0"));
  CHECK(!semver::is_newer("0.0.3", "0.0.3") && !semver::is_newer("0.0.2", "0.0.3"));
  CHECK(!semver::is_newer("0.0.4-rc1", "0.0.3") && !semver::is_newer("junk", "0.0.3"));   // a release that is not a plain version is never offered
}

// A signature made by ssh-keygen -Y sign -n eh3d-release with a key made for this test only (its public half below), over the message below.
static const std::uint8_t kTestKey[32] = {0xb0, 0x8a, 0xb0, 0x24, 0x74, 0x4a, 0xbe, 0x21, 0x24, 0x78, 0xaa, 0x92, 0x6c, 0xe7, 0x77, 0x49, 0xbb, 0x90, 0x6c, 0x57, 0x76, 0x27, 0x87, 0xf2, 0xe3, 0x59, 0x01, 0xdc, 0x85, 0xf5, 0x39, 0xc9};
static const char* kTestMessage = "EH3D node image for the test of the signature\n";
static const char* kTestSignature =
    "-----BEGIN SSH SIGNATURE-----\n"
    "U1NIU0lHAAAAAQAAADMAAAALc3NoLWVkMjU1MTkAAAAgsIqwJHRKviEkeKqSbOd3SbuQbF\n"
    "d2J4fy41kB3IX1OckAAAAMZWgzZC1yZWxlYXNlAAAAAAAAAAZzaGE1MTIAAABTAAAAC3Nz\n"
    "aC1lZDI1NTE5AAAAQFqGnIlGGzxTu6ZIDQq9hTtyfP2ZJYtwU6jFYoGaKmxh2ocQnvUmiJ\n"
    "tv1AyrbvjL8QcBZ233LGprMAe2T/sqLA4=\n"
    "-----END SSH SIGNATURE-----\n";

static void signatures() {
  const std::string message = kTestMessage;
  std::uint8_t sha512[64];
  ed25519::sha512(reinterpret_cast<const std::uint8_t*>(message.data()), message.size(), sha512);
  CHECK(release_sig::check(kTestSignature, sha512, nullptr, kTestKey) == release_sig::Verdict::Good);
  // another key (the one of the releases did not make this test signature), another message, a damaged file, a file that is not a signature
  CHECK(release_sig::check(kTestSignature, sha512, nullptr) == release_sig::Verdict::OtherKey);
  std::uint8_t other[64];
  const std::string changed = message + "x";
  ed25519::sha512(reinterpret_cast<const std::uint8_t*>(changed.data()), changed.size(), other);
  CHECK(release_sig::check(kTestSignature, other, nullptr, kTestKey) == release_sig::Verdict::Bad);
  std::string damaged = kTestSignature;
  damaged[200] = damaged[200] == 'A' ? 'B' : 'A';
  CHECK(release_sig::check(damaged, sha512, nullptr, kTestKey) != release_sig::Verdict::Good);
  CHECK(release_sig::check("not a signature", sha512, nullptr, kTestKey) == release_sig::Verdict::NotASignature);
  CHECK(release_sig::check(std::string(4096, 'A'), sha512, nullptr, kTestKey) == release_sig::Verdict::NotASignature);
  // the hash the signature names must be the one computed: a sha512 signature cannot be checked with only the sha256
  std::uint8_t sha256[32] = {};
  CHECK(release_sig::check(kTestSignature, nullptr, sha256, kTestKey) == release_sig::Verdict::OtherHash);
  // the signature is found next to the image of this board, and not taken from another file
  json::Value signed_release;
  CHECK(json::parse("{\"assets\":[" + asset("eh3d-node-bungard-0.0.4-s3-eth-app.bin") + "," + asset("eh3d-node-bungard-0.0.4-s3-eth-app.bin.sig") + "," + asset("eh3d-node-bungard-0.0.4-s3-wifi-app.bin") + "]}", signed_release));
  CHECK(release::pick(signed_release.get("assets"), "eh3d-node-bungard", "s3-eth").signature_url == kBase + "eh3d-node-bungard-0.0.4-s3-eth-app.bin.sig");
  CHECK(release::pick(signed_release.get("assets"), "eh3d-node-bungard", "s3-wifi").signature_url.empty());
  // what the parts say
  release_sig::Signature s;
  CHECK(release_sig::parse(kTestSignature, s) && s.name_space == "eh3d-release" && s.hash_algorithm == "sha512" && s.reserved.empty());
  CHECK(std::string(release_sig::error_code(release_sig::Verdict::OtherKey)) == "signature_other_key");
  CHECK(std::string(release_sig::error_code(release_sig::Verdict::Good)).empty());
}

// The signature of an image uploaded from the panel: sent first, used once, and required unless the bench setting lets an unsigned image in.
static void uploaded_signatures() {
  const std::string message = kTestMessage;
  std::uint8_t sha512[64];
  ed25519::sha512(reinterpret_cast<const std::uint8_t*>(message.data()), message.size(), sha512);
  CHECK(std::string(upload_sig::judge(false, kTestSignature, sha512, nullptr, kTestKey)).empty());
  CHECK(std::string(upload_sig::judge(false, "", sha512, nullptr, kTestKey)) == "upload_no_signature");
  CHECK(std::string(upload_sig::judge(true, "", sha512, nullptr, kTestKey)).empty());   // the bench setting
  // a signature that was sent is checked also on a bench: another key or another image is refused
  CHECK(std::string(upload_sig::judge(true, kTestSignature, sha512, nullptr)) == "upload_signature_bad");
  std::uint8_t other[64];
  const std::string changed = message + "x";
  ed25519::sha512(reinterpret_cast<const std::uint8_t*>(changed.data()), changed.size(), other);
  CHECK(std::string(upload_sig::judge(false, kTestSignature, other, nullptr, kTestKey)) == "upload_signature_bad");
  // the version of an uploaded image or of the other slot: only a newer one, unless the bench setting is on
  CHECK(std::string(upload_sig::judge_version(false, "1.2.4", "1.2.3")).empty());
  CHECK(std::string(upload_sig::judge_version(false, "1.2.3", "1.2.3")) == "not_newer");
  CHECK(std::string(upload_sig::judge_version(false, "1.2.2", "1.2.3")) == "not_newer");
  CHECK(std::string(upload_sig::judge_version(false, "1.10.0", "1.9.9")).empty());
  CHECK(std::string(upload_sig::judge_version(false, "garbage", "1.2.3")) == "not_newer");
  CHECK(std::string(upload_sig::judge_version(true, "1.0.0", "1.2.3")).empty());
  // kept for a while and given once
  upload_sig::Pending pending;
  CHECK(!pending.put("", 0) && !pending.put(std::string(4096, 'A'), 0) && !pending.waiting());
  CHECK(pending.put(kTestSignature, 1000) && pending.waiting());
  CHECK(pending.take(1000 + upload_sig::kKeepMs) == kTestSignature);
  CHECK(pending.take(1000 + upload_sig::kKeepMs).empty() && !pending.waiting());
  CHECK(pending.put(kTestSignature, 1000));
  CHECK(pending.take(1001 + upload_sig::kKeepMs).empty());   // waited too long
  CHECK(pending.put(kTestSignature, 5000));
  CHECK(pending.take(4000).empty());                          // a clock that went back gives nothing
}

// ---- what a received image and a slow request can do -------------------------------------------------------------------------------------

struct FakeSlot {
  std::vector<std::uint8_t> bytes = std::vector<std::uint8_t>(8192, 0xFF);  // erased flash
  bool write(std::size_t offset, const std::uint8_t* data, std::size_t n) {
    if (offset + n > bytes.size()) return false;
    for (std::size_t i = 0; i < n; ++i) bytes[offset + i] = data[i];
    return true;
  }
  bool erase_header() {
    for (std::size_t i = 0; i < 4096; ++i) bytes[i] = 0xFF;
    return true;
  }
  bool bootable() const { return bytes[0] == 0xE9; }  // the magic byte of an image
};

static std::vector<std::uint8_t> an_image(std::size_t n) {
  std::vector<std::uint8_t> image(n);
  for (std::size_t i = 0; i < n; ++i) image[i] = static_cast<std::uint8_t>(i * 7 + 1);
  image[0] = 0xE9;
  return image;
}

template <class Image>
static void feed(Image& image, const std::vector<std::uint8_t>& data, std::size_t step) {
  for (std::size_t at = 0; at < data.size(); at += step) CHECK(image.write(data.data() + at, data.size() - at < step ? data.size() - at : step));
}

static void only_an_accepted_image_can_be_started() {
  const std::vector<std::uint8_t> data = an_image(5000);
  for (std::size_t step : {std::size_t{1}, std::size_t{7}, std::size_t{2048}, std::size_t{5000}}) {
    FakeSlot refused;
    {
      ota::SlotImage<FakeSlot> image(refused);
      feed(image, data, step);
      CHECK(!refused.bootable());  // every byte has arrived and the signature is not judged yet (or the power goes now)
    }
    CHECK(!refused.bootable());    // refused, or the upload was cut
    FakeSlot late;
    {
      ota::SlotImage<FakeSlot> image(late);
      feed(image, data, step);
      CHECK(image.commit());       // refused after that: another board, another project, an older version
    }
    CHECK(!late.bootable());
    FakeSlot accepted;
    {
      ota::SlotImage<FakeSlot> image(accepted);
      feed(image, data, step);
      CHECK(image.commit());
      image.keep();
    }
    CHECK(accepted.bootable());
    CHECK(std::vector<std::uint8_t>(accepted.bytes.begin(), accepted.bytes.begin() + 5000) == data);
  }
}

// A client that sends one byte every `every_ms`, asked with the 10 s wait of the socket.
static bodyread::Result slow_client(std::size_t total, std::uint32_t every_ms, std::uint32_t& spent_ms) {
  std::uint32_t now = 0, next = every_ms;
  const auto recv = [&](std::size_t, std::size_t want) {
    if (every_ms == 0) return static_cast<int>(want);
    if (next - now > 10000) { now += 10000; return 0; }
    now = next;
    next += every_ms;
    return 1;
  };
  const bodyread::Result result = bodyread::read(total, recv, [&] { return now; });
  spent_ms = now;
  return result;
}

static void a_slow_body_does_not_keep_the_server() {
  std::uint32_t spent = 0;
  CHECK(slow_client(12000, 0, spent) == bodyread::Result::kDone);
  CHECK(slow_client(3, 1000, spent) == bodyread::Result::kDone);
  CHECK(slow_client(12000, 14000, spent) == bodyread::Result::kTooSlow && spent <= 20000);
  CHECK(slow_client(12000, 1000, spent) == bodyread::Result::kTooSlow && spent <= 20000);
  CHECK(slow_client(12000, 1000000, spent) == bodyread::Result::kStalled && spent <= 30000);
  CHECK(bodyread::read(4, [](std::size_t, std::size_t) { return -1; }, [] { return std::uint32_t{0}; }) == bodyread::Result::kClosed);
}

int main() {
  official_addresses();
  picking_the_image();
  buffers_and_errors();
  versions();
  signatures();
  uploaded_signatures();
  only_an_accepted_image_can_be_started();
  a_slow_body_does_not_keep_the_server();
  std::printf("%d checks, %d failures\n", checks, failures);
  return failures == 0 ? 0 : 1;
}
