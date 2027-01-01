// =============================================================================
// EH3D-NODE-BUNGARD - main/web_server.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-BUNGARD - the node's web panel and its JSON API (the settings, the machine's status, the users, the network, the update and the log).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
//
// One dispatcher serves /api/v1/*: it checks the session, reads a bounded body, calls the handler for the method and path and answers
// JSON. Errors are short codes ({"error":"invalid"}), never sentences: the panel translates them into the eight languages.
// The panel itself (index.html, app.js, style.css) is embedded compressed in the firmware, so an update of the firmware updates it too.
#include "web_server.hpp"
#include "node_guard.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <new>
#include <optional>
#include <string>
extern "C" {
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "esp_https_server.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mbedtls/sha256.h"
#include "mbedtls/sha512.h"
#include "sdkconfig.h"
}
#include "core/admin_sources.hpp"
#include "core/auth.hpp"
#include "core/body_read.hpp"
#include "core/board.hpp"
#include "core/netplan.hpp"
#include "core/ota_slot.hpp"
#include "core/password_again.hpp"
#include "core/release_sig.hpp"
#include "core/server_update.hpp"
#include "core/upload_sig.hpp"
#include "core/json.hpp"
#include "core/known_sources.hpp"
#include "core/web_policy.hpp"
#include "entropy.hpp"
#include "github_update.hpp"
#include "log_buffer.hpp"
#include "link_server.hpp"
#include "machine_api.hpp"
#include "api_shared.hpp"
#include "clock_sync.hpp"
#include "network.hpp"
#include "node_store.hpp"
#include "slot_flash.hpp"
#include "tls_cert.hpp"

extern const std::uint8_t index_html_gz_start[] asm("_binary_index_html_gz_start");
extern const std::uint8_t index_html_gz_end[] asm("_binary_index_html_gz_end");
extern const std::uint8_t app_js_gz_start[] asm("_binary_app_js_gz_start");
extern const std::uint8_t app_js_gz_end[] asm("_binary_app_js_gz_end");
extern const std::uint8_t style_css_gz_start[] asm("_binary_style_css_gz_start");
extern const std::uint8_t style_css_gz_end[] asm("_binary_style_css_gz_end");

namespace eh3d::web {
namespace {
using api::status_json;
using api::version_text;
constexpr char kTag[] = "eh3d-web";
constexpr char kCookie[] = "eh3d_session";
// The page over HTTPS gets its own cookie name: a browser will not let a plain-HTTP page overwrite a "Secure" cookie of the same name,
// so with one shared name a login over HTTP after one over HTTPS looked as if it did nothing.
constexpr char kCookieTls[] = "eh3d_session_tls";
constexpr std::size_t kMaxBody = 12 * 1024;
constexpr std::size_t kMaxFirmware = ota::kSlotBytes;

std::mutex g_lock;
std::mutex g_setup_lock;
auth::SessionTable g_sessions;
auth::LoginThrottle g_throttle;
auth::LoginThrottle g_user_throttle;   // the wrong passwords of one person, from any address
auth::KnownSources g_known_sources;    // where each person signed in from lately: a block of the person does not keep them out (a stranger could otherwise lock the owner out)
server_update::Nonces g_nonces;        // the nonces given to the server (core/server_update.hpp), under g_lock
auth::LoginThrottle g_update_throttle;   // wrong proofs of an update from the server: the rules of wrong passwords, a count of their own, under g_lock
config::Settings g_started_with;
httpd_handle_t g_server = nullptr;       // plain HTTP, port 80
httpd_handle_t g_tls_server = nullptr;   // HTTPS, port 443, when the settings ask for it
tlscert::Material g_material;

// Whether a request came over TLS: it arrived on the HTTPS server.
bool is_tls(httpd_req_t* r) { return g_tls_server != nullptr && r->handle == g_tls_server; }
std::string cookie_name(httpd_req_t* r) { return is_tls(r) ? kCookieTls : kCookie; }

std::uint64_t now_ms() { return static_cast<std::uint64_t>(esp_timer_get_time()) / 1000ULL; }

// Tells the guard that an image is being written for as long as it lives.
struct FirmwareWrite {
  FirmwareWrite() { nodeguard::note_firmware_write(true); }
  ~FirmwareWrite() { nodeguard::note_firmware_write(false); }
  FirmwareWrite(const FirmwareWrite&) = delete;
  FirmwareWrite& operator=(const FirmwareWrite&) = delete;
};

// ---- answering -----------------------------------------------------------------------------------------------------------------

const char* status_line(int code) {
  switch (code) {
    case 200: return "200 OK";
    case 400: return "400 Bad Request";
    case 401: return "401 Unauthorized";
    case 403: return "403 Forbidden";
    case 404: return "404 Not Found";
    case 408: return "408 Request Timeout";
    case 409: return "409 Conflict";
    case 413: return "413 Payload Too Large";
    case 422: return "422 Unprocessable Entity";
    case 423: return "423 Locked";
    case 429: return "429 Too Many Requests";
    case 500: return "500 Internal Server Error";
    case 503: return "503 Service Unavailable";
    default: return "500 Internal Server Error";
  }
}

void security_headers(httpd_req_t* r) {
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  httpd_resp_set_hdr(r, "X-Content-Type-Options", "nosniff");
  httpd_resp_set_hdr(r, "X-Frame-Options", "DENY");
  httpd_resp_set_hdr(r, "Referrer-Policy", "no-referrer");
  httpd_resp_set_hdr(r, "Content-Security-Policy", "default-src 'self'; img-src 'self' data:; style-src 'self'; script-src 'self'; frame-ancestors 'none'");
}

esp_err_t send_json(httpd_req_t* r, int code, const std::string& body) {
  security_headers(r);
  httpd_resp_set_status(r, status_line(code));
  httpd_resp_set_type(r, "application/json");
  return httpd_resp_send(r, body.c_str(), static_cast<ssize_t>(body.size()));
}

esp_err_t send_error(httpd_req_t* r, int code, const char* error) {
  json::Writer w;
  w.begin_object().field("error", error).end_object();
  return send_json(r, code, w.str());
}

esp_err_t send_ok(httpd_req_t* r, bool restart_required = false) {
  json::Writer w;
  w.begin_object().field("ok", true).field("restart_required", restart_required).end_object();
  return send_json(r, 200, w.str());
}

esp_err_t send_asset(httpd_req_t* r, const std::uint8_t* begin, const std::uint8_t* end, const char* type) {
  security_headers(r);
  httpd_resp_set_hdr(r, "Cache-Control", "no-cache");
  httpd_resp_set_hdr(r, "Content-Encoding", "gzip");
  httpd_resp_set_type(r, type);
  return httpd_resp_send(r, reinterpret_cast<const char*>(begin), static_cast<ssize_t>(end - begin));
}

// ---- reading the request ------------------------------------------------------------------------------------------------------

std::string header(httpd_req_t* r, const char* name) {
  const std::size_t length = httpd_req_get_hdr_value_len(r, name);
  if (length == 0 || length > 1024) return "";
  std::string value(length + 1, '\0');
  if (httpd_req_get_hdr_value_str(r, name, value.data(), value.size()) != ESP_OK) return "";
  value.resize(std::strlen(value.c_str()));
  return value;
}

// The session token of a request: the cookie, or "Authorization: Bearer".
std::string token_of(httpd_req_t* r) {
  const std::string cookies = header(r, "Cookie");
  const std::string key = cookie_name(r) + "=";
  std::size_t at = 0;
  while (at < cookies.size()) {
    while (at < cookies.size() && (cookies[at] == ' ' || cookies[at] == ';')) ++at;
    if (cookies.compare(at, key.size(), key) == 0) {
      const std::size_t start = at + key.size(), end = cookies.find(';', start);
      return cookies.substr(start, end == std::string::npos ? std::string::npos : end - start);
    }
    at = cookies.find(';', at);
    if (at == std::string::npos) break;
  }
  const std::string bearer = header(r, "Authorization");
  if (bearer.compare(0, 7, "Bearer ") == 0) return bearer.substr(7);
  return "";
}

std::uint32_t source_of(httpd_req_t* r) {
  sockaddr_in6 address{};
  socklen_t length = sizeof address;
  if (getpeername(httpd_req_to_sockfd(r), reinterpret_cast<sockaddr*>(&address), &length) != 0) return 0;
  if (address.sin6_family == AF_INET) return ntohl(reinterpret_cast<sockaddr_in*>(&address)->sin_addr.s_addr);
  if (address.sin6_family != AF_INET6) return 0;   // a family this node does not know is never a source it accepts
  // an IPv4 address that lwIP reports in its IPv6 form (::ffff:a.b.c.d) is that address; any other IPv6 address is not readable and the panel refuses it
  std::uint8_t bytes[16];
  std::memcpy(bytes, address.sin6_addr.s6_addr, sizeof bytes);
  return adminsrc::source_from_ipv6(bytes);
}

// The bytes of the body of the request in hand that have been taken (each server answers from a task of its own).
thread_local std::size_t t_body_read = 0;

std::uint32_t body_clock_ms() { return static_cast<std::uint32_t>(esp_timer_get_time() / 1000); }

// One wait of the socket for the next bytes of the body, as core/body_read.hpp asks for them.
int receive_body(httpd_req_t* r, char* to, std::size_t want) {
  const int n = httpd_req_recv(r, to, want);
  if (n == HTTPD_SOCK_ERR_TIMEOUT) return 0;
  if (n <= 0) return -1;
  t_body_read += static_cast<std::size_t>(n);
  return n;
}

// A request given up: its connection is not read any more, so the server does not wait for the rest of the body before it closes it.
void abandon_body(httpd_req_t* r) {
  shutdown(httpd_req_to_sockfd(r), SHUT_RD);
  t_body_read = r->content_len;
}

// What a handler left of a body would be read and dropped by the server for as long as the client cares to send it, with no login asked: it is done here, with the same limits.
void finish_body(httpd_req_t* r) {
  if (t_body_read >= r->content_len) return;
  char sink[256];
  const auto recv = [r, &sink](std::size_t, std::size_t want) { return receive_body(r, sink, want < sizeof sink ? want : sizeof sink); };
  if (bodyread::read(r->content_len - t_body_read, recv, body_clock_ms) != bodyread::Result::kDone) abandon_body(r);
}

bool take_body(httpd_req_t* r, char* to, std::size_t total) {
  const auto recv = [r, to](std::size_t at, std::size_t want) { return receive_body(r, to + at, want); };
  if (bodyread::read(total, recv, body_clock_ms) == bodyread::Result::kDone) return true;
  abandon_body(r);
  return false;
}

bool read_body(httpd_req_t* r, std::string& body, std::size_t limit = kMaxBody) {
  body.clear();
  if (r->content_len > limit) return false;
  body.resize(r->content_len);
  // A client that sends nothing, or a byte now and then, is given up (core/body_read.hpp): the server has one task for everybody, the stop button of the panel too.
  return take_body(r, body.data(), body.size());
}

// The body as a JSON object, or an error already sent.
bool read_json(httpd_req_t* r, json::Value& document) {
  std::string body;
  if (!read_body(r, body)) { send_error(r, 413, "too_large"); return false; }
  if (!json::parse(body, document) || !document.is_object()) { send_error(r, 400, "not_json"); return false; }
  return true;
}

// ---- sessions -------------------------------------------------------------------------------------------------------------------

struct Who {
  bool ok = false;
  std::string user;
  auth::Role role = auth::Role::kViewer;
  std::string token;
};

Who authenticate(httpd_req_t* r) {
  Who who;
  who.token = token_of(r);
  if (who.token.empty()) return who;
  std::lock_guard<std::mutex> guard(g_lock);
  const auth::Session* session = g_sessions.touch(who.token, now_ms());
  if (session == nullptr) return who;
  who.ok = true;
  who.user = session->user;
  who.role = session->role;
  return who;
}

// Answers the request with an error and returns false unless the caller is signed in (and an administrator when `admin`).
bool require(httpd_req_t* r, Who& who, bool admin, bool writes) {
  if (store::users_empty()) { send_error(r, 403, "setup_required"); return false; }
  who = authenticate(r);
  if (!who.ok) { send_error(r, 401, "unauthorized"); return false; }
  // A request that changes anything must carry a header a web page from another site cannot add without permission.
  if (writes && header(r, "X-Requested-With") != "eh3d") { send_error(r, 403, "forbidden"); return false; }
  if (admin && who.role != auth::Role::kAdmin) { send_error(r, 403, "forbidden"); return false; }
  // Writing the flash (settings, users, an update) stops the external RAM for a moment, where the queue of bytes for the control unit may live: nothing is written while the machine is armed.
  if (writes && (link_state().armed || link_state().draining)) { send_error(r, 409, "machine_armed"); return false; }
  return true;
}

// httpd_resp_set_hdr keeps only a pointer to the header's text, not a copy of it, so that text must stay alive until the response is actually
// sent - which happens back in the caller, after this function has returned. The cookie is therefore written into a string the CALLER owns
// (cookie_out), not one of this function's own locals (one was tried first: the cookie came out as a few bytes of whatever used that stack
// slot next - the login looked to succeed but no browser ever kept a session, found for real on a radar node's own panel).
void start_session(httpd_req_t* r, const std::string& user, auth::Role role, std::string& cookie_out, bool remember = false) {
  std::uint8_t bytes[24];
  random_bytes(bytes, sizeof bytes);
  const std::string token = auth::to_hex(bytes, sizeof bytes);
  {
    std::lock_guard<std::mutex> guard(g_lock);
    g_sessions.create(token, user, role, now_ms(), remember);
  }
  const int max_age = remember ? 30 * 24 * 3600 : 1800;
  cookie_out = cookie_name(r) + "=" + token + "; " + webpolicy::cookie_attributes(is_tls(r), max_age);
  httpd_resp_set_hdr(r, "Set-Cookie", cookie_out.c_str());
}

// ---- handlers -----------------------------------------------------------------------------------------------------------------------

esp_err_t get_session(httpd_req_t* r) {
  const Who who = authenticate(r);
  const config::Settings s = store::settings();
  const network::Status n = network::status();
  json::Writer w;
  w.begin_object().field("setup", store::users_empty()).field("authenticated", who.ok).field("user", who.ok ? who.user : "").field("role", who.ok ? auth::to_text(who.role) : "")
      .field("node_id", s.node_id).field("language", s.language).field("version", version_text()).field("setup_ssid", n.ap_setup ? n.ap_ssid : "").field("mac", n.mac)
      .field("kind", "bungard").field("board", board::kId).field("cert_sha256", tls_status().fingerprint).field("ethernet", board::kHasEthernet).end_object();
  return send_json(r, 200, w.str());
}

// The answer when the node as a whole has seen too many wrong passwords this minute.
esp_err_t send_minute_wait(httpd_req_t* r, unsigned wait_s) {
  json::Writer w;
  w.begin_object().field("error", "too_many_attempts").field("wait_s", static_cast<int>(wait_s)).end_object();
  return send_json(r, 429, w.str());
}

esp_err_t post_setup(httpd_req_t* r) {
  // A login or a set-up, like every request that changes something, must carry the header a page from another site cannot add: another site could otherwise sign a person in to an account it chose.
  if (header(r, "X-Requested-With") != "eh3d") return send_error(r, 403, "forbidden");
  if (!store::users_empty()) return send_error(r, 403, "forbidden");
  json::Value in;
  if (!read_json(r, in)) return ESP_OK;
  const std::uint32_t source = source_of(r);
  {
    std::lock_guard<std::mutex> guard(g_lock);
    if (!g_throttle.allowed(source, now_ms())) return send_error(r, 429, "too_many_attempts");
    if (!g_throttle.minute_allowed(now_ms())) return send_minute_wait(r, g_throttle.minute_wait_s(now_ms()));
  }
  const std::string code = in.string_or("code", "");
  if (!auth::same_text(code, store::setup_code())) {
    std::lock_guard<std::mutex> guard(g_lock);
    g_throttle.failure(source, now_ms());
    g_throttle.minute_failure(now_ms());
    return send_error(r, 403, "wrong_code");
  }
  const std::string user = in.string_or("user", ""), password = in.string_or("password", "");
  // What the node needs to be reachable after the setup: the Wi-Fi network it is to join (optional), and its own network, named after the board and keyed
  // with the setup code the administrator has just used (it can be changed in the panel).
  config::Settings s = store::settings();
  const std::string language = in.string_or("language", "");
  if (config::language_is_known(language)) s.language = language;
  const std::string wifi_ssid = in.string_or("wifi_ssid", ""), wifi_password = in.string_or("wifi_password", "");
  // A Wi-Fi network given here is how a node with no cable is set up on a bench: it is then the way in, whatever the board has.
  if (!wifi_ssid.empty()) { s.uplink = config::Uplink::kWifi; s.sta.enabled = true; s.sta.ssid = wifi_ssid; s.sta.password = wifi_password; }
  if (!s.ap.enabled) {
    s.ap.enabled = true;
    s.ap.ssid = "EH3D-NODE-BUNGARD-" + netplan::upper(store::mac_tail());
    s.ap.security = config::WifiSecurity::kWpa2;
    s.ap.password = code;
  }
  const config::Problems problems = config::validate(s);
  if (!problems.empty()) {
    json::Writer w;
    w.begin_object().field("error", "invalid").key("problems").raw(api::problems_json(problems)).end_object();
    return send_json(r, 422, w.str());
  }
  auth::Result result;
  {
    // The plain port and the HTTPS one can both be answering a set-up at the same moment: "there is still no administrator" and "create the first one" are one step, so two cannot be made.
    std::lock_guard<std::mutex> once(g_setup_lock);
    result = auth::Result::kExists;
    if (store::users_empty()) {
      // the settings first: a node that cannot write them says so and stays in set-up, instead of restarting with an administrator and without its network
      if (!store::save_settings(s)) return send_error(r, 500, "storage");
      result = store::user_add(user, password, auth::Role::kAdmin);
    }
  }
  if (result == auth::Result::kExists) return send_error(r, 403, "forbidden");
  if (result == auth::Result::kInvalidName) return send_error(r, 422, "invalid_name");
  if (result == auth::Result::kWeakPassword) return send_error(r, 422, "weak_password");
  if (result != auth::Result::kOk) return send_error(r, 500, "storage");
  {
    std::lock_guard<std::mutex> guard(g_lock);
    g_throttle.success(source);
  }
  ESP_LOGI(kTag, "setup complete: the administrator \"%s\" exists; the node restarts to close the setup network", user.c_str());
  std::string cookie;
  start_session(r, user, auth::Role::kAdmin, cookie);
  restart_after(4000);
  return send_ok(r, true);
}

esp_err_t post_login(httpd_req_t* r) {
  // A login or a set-up, like every request that changes something, must carry the header a page from another site cannot add: another site could otherwise sign a person in to an account it chose.
  if (header(r, "X-Requested-With") != "eh3d") return send_error(r, 403, "forbidden");
  if (store::users_empty()) return send_error(r, 403, "setup_required");
  json::Value in;
  if (!read_json(r, in)) return ESP_OK;
  const std::uint32_t source = source_of(r);
  const std::string user = in.string_or("user", ""), password = in.string_or("password", "");
  // Wrong passwords are counted for the person as well as for the address: a guess against one account is slowed down wherever it comes from, and behind the server's proxy (where every
  // request has the same address) one mistyped name does not stop everybody.
  const std::uint32_t person = auth::user_key(user);
  {
    std::lock_guard<std::mutex> guard(g_lock);
    const password_again::Wait wait = password_again::before_try(g_throttle, g_user_throttle, g_known_sources.knows(person, source, now_ms()), source, person, now_ms());
    if (wait.blocked || wait.minute) return send_minute_wait(r, wait.seconds);   // the same answer: too_many_attempts and how long
  }
  auth::Role role = auth::Role::kViewer;
  if (!store::user_verify(user, password, role)) {
    std::lock_guard<std::mutex> guard(g_lock);
    password_again::after_try(g_throttle, g_user_throttle, source, person, now_ms(), false);
    return send_error(r, 401, "wrong_credentials");
  }
  {
    std::lock_guard<std::mutex> guard(g_lock);
    password_again::after_try(g_throttle, g_user_throttle, source, person, now_ms(), true);
    g_known_sources.remember(person, source, now_ms());
  }
  std::string cookie;
  start_session(r, user, role, cookie, in.bool_or("remember", false));
  return send_ok(r);
}

esp_err_t post_logout(httpd_req_t* r) {
  // Like every request that changes something, it must carry the header a page from another site cannot add: another site could otherwise sign the person out.
  if (header(r, "X-Requested-With") != "eh3d") return send_error(r, 403, "forbidden");
  const std::string token = token_of(r);
  if (!token.empty()) {
    std::lock_guard<std::mutex> guard(g_lock);
    g_sessions.end(token);
  }
  const std::string expired = cookie_name(r) + "=; " + webpolicy::cookie_attributes(is_tls(r), 0);
  httpd_resp_set_hdr(r, "Set-Cookie", expired.c_str());
  return send_ok(r);
}

// ---- the password, asked again ------------------------------------------------------------------------------------------------------
// Some changes (core/password_again.hpp) are not saved on the word of an open session alone. Answers with an error and returns false unless `password` is the one of the person signed in.
// The limit on wrong passwords is the one of the sign-in. The password is never logged.
bool confirm_password(httpd_req_t* r, const Who& who, const std::string& password) {
  if (password.empty()) { send_error(r, 403, "password_again"); return false; }
  const std::uint32_t source = source_of(r), person = auth::user_key(who.user);
  {
    std::lock_guard<std::mutex> guard(g_lock);
    const password_again::Wait wait = password_again::before_try(g_throttle, g_user_throttle, g_known_sources.knows(person, source, now_ms()), source, person, now_ms());
    if (wait.blocked || wait.minute) { send_minute_wait(r, wait.seconds); return false; }
  }
  auth::Role role = auth::Role::kViewer;
  const bool right = store::user_verify(who.user, password, role);
  {
    std::lock_guard<std::mutex> guard(g_lock);
    password_again::after_try(g_throttle, g_user_throttle, source, person, now_ms(), right);
  }
  if (!right) {
    ESP_LOGW(kTag, "wrong password of \"%s\" for a change that asks for it again", who.user.c_str());
    send_error(r, 403, "wrong_password");
  }
  return right;
}

// The same for a settings document (the body of PUT config, or of PUT machine inside its "machine" member): true when it may go on to be saved.
// A document that would be refused anyway is let through, so that the person is told what is wrong with it.
bool may_save(httpd_req_t* r, const Who& who, const std::string& document, const std::string& password) {
  const std::unique_ptr<config::Settings> before(new (std::nothrow) config::Settings(store::settings()));
  const std::unique_ptr<config::Settings> after(new (std::nothrow) config::Settings());
  if (!before || !after) { send_error(r, 500, "storage"); return false; }
  config::Problems problems;
  if (!config::load(document, *before, *after, problems) || !password_again::needed(*before, *after)) return true;
  return confirm_password(r, who, password);
}

// The password a request carries, or an empty text.
std::string password_in(const std::string& body) {
  json::Value document;
  if (!json::parse(body, document) || !document.is_object()) return std::string();
  return document.string_or(password_again::kField, "");
}

esp_err_t get_config(httpd_req_t* r) {
  Who who;
  if (!require(r, who, false, false)) return ESP_OK;
  return send_json(r, 200, api::config_get_json());
}

// An admin's "download the whole configuration" - secrets included, the same document the flash keeps - to clone it onto an identical
// board when setting up more than one.
// The secrets leave the node with it, so an open session alone does not get it: the password comes in the body.
esp_err_t post_config_export(httpd_req_t* r) {
  Who who;
  if (!require(r, who, true, false)) return ESP_OK;
  std::string body;
  if (!read_body(r, body)) return send_error(r, 413, "too_large");
  if (!confirm_password(r, who, password_in(body))) return ESP_OK;
  return send_json(r, 200, api::config_export_json());
}

esp_err_t put_config(httpd_req_t* r) {
  Who who;
  if (!require(r, who, true, true)) return ESP_OK;
  std::string body;
  if (!read_body(r, body)) return send_error(r, 413, "too_large");
  // A list of networks that would shut out the person who is saving it is refused: they would need a factory reset to come back.
  {
    json::Value document;
    if (json::parse(body, document) && document.is_object()) {
      const json::Value* web = document.get("web");
      if (web != nullptr && web->is_object() && web->get("admin_sources") != nullptr) {
        const std::string wanted = web->string_or("admin_sources", "");
        if (adminsrc::valid_list(wanted) && !adminsrc::allowed(source_of(r), wanted)) return send_error(r, 422, "would_lock_out");
      }
    }
  }
  if (!may_save(r, who, body, password_in(body))) return ESP_OK;
  config::Problems problems;
  bool restart_required = false;
  switch (api::put_config(body, problems, restart_required)) {
    case api::PutResult::kSaved:
      ESP_LOGI(kTag, "settings saved by \"%s\"", who.user.c_str());
      return send_ok(r, restart_required);
    case api::PutResult::kInvalid: {
      json::Writer w;
      w.begin_object().field("error", "invalid").key("problems").raw(api::problems_json(problems)).end_object();
      return send_json(r, 422, w.str());
    }
    case api::PutResult::kStorage: break;
  }
  return send_error(r, 500, "storage");
}

// The search takes seconds: it runs in a task of its own with a copy of the request, so that the only task of the web server stays free for the stop button.
void wifi_scan_task(void* arg) {
  httpd_req_t* r = static_cast<httpd_req_t*>(arg);
  {   // the strings are freed here: vTaskDelete does not run destructors
    std::string data, error;
    if (api::wifi_scan_json(data, error)) send_json(r, 200, data);
    else send_error(r, 503, error.empty() ? "scan_failed" : error.c_str());
  }
  httpd_req_async_handler_complete(r);
  vTaskDelete(nullptr);
}

esp_err_t get_wifi_scan(httpd_req_t* r) {
  Who who;
  if (!require(r, who, true, false)) return ESP_OK;
  // the radio leaves its channel while it searches, and the program that drives the machine may be on it: none is made while the machine is armed or finishing a job
  if (link_state().armed || link_state().draining) return send_error(r, 409, "machine_armed");
  httpd_req_t* later = nullptr;
  if (httpd_req_async_handler_begin(r, &later) != ESP_OK) return send_error(r, 503, "scan_failed");
  if (xTaskCreate(wifi_scan_task, "wifi-scan", 6144, later, 2, nullptr) != pdPASS) {
    send_error(later, 503, "scan_failed");
    httpd_req_async_handler_complete(later);
  }
  return ESP_OK;
}

esp_err_t get_status(httpd_req_t* r) {
  Who who;
  if (!require(r, who, false, false)) return ESP_OK;
  return send_json(r, 200, status_json());
}

// ---- the machine ---------------------------------------------------------------------------------------------------------------------
// The panel only shows the machine and sets it up: moving it goes through the authenticated TCP link, never through a page.

esp_err_t get_machine(httpd_req_t* r) {
  Who who;
  if (!require(r, who, false, false)) return ESP_OK;
  return send_json(r, 200, machine::settings_json());
}

esp_err_t get_machine_status(httpd_req_t* r) {
  Who who;
  if (!require(r, who, false, false)) return ESP_OK;
  return send_json(r, 200, machine::status_json());
}

esp_err_t get_machine_pins(httpd_req_t* r) {
  Who who;
  if (!require(r, who, false, false)) return ESP_OK;
  return send_json(r, 200, api::pins_json());
}

// The stop button: anyone signed in stops the machine now (queue emptied, spindle and drivers off), also when no program is connected and when the node is finishing the job it holds.
// It is the only thing the panel does to the machine, and it can only make it safer. It is not refused while the machine is armed.
esp_err_t post_machine_stop(httpd_req_t* r) {
  Who who;
  if (!require(r, who, false, false)) return ESP_OK;
  if (header(r, "X-Requested-With") != "eh3d") return send_error(r, 403, "forbidden");
  ESP_LOGW(kTag, "stop button pressed by \"%s\"", who.user.c_str());
  link_emergency_stop();
  return send_json(r, 200, "{\"requested\":true}");   // the order is given; the status says when the machine is stopped
}

esp_err_t put_machine(httpd_req_t* r) {
  Who who;
  if (!require(r, who, true, true)) return ESP_OK;
  std::string body;
  if (!read_body(r, body)) return send_error(r, 413, "too_large");
  if (!may_save(r, who, "{\"machine\":" + body + "}", password_in(body))) return ESP_OK;
  config::Problems problems;
  bool restart_required = false;
  switch (machine::put_settings(body, problems, restart_required)) {
    case machine::PutResult::kSaved:
      ESP_LOGI(kTag, "machine settings saved by \"%s\"%s", who.user.c_str(), restart_required ? " (they apply after a restart)" : "");
      return send_json(r, 200, machine::saved_json(restart_required));
    case machine::PutResult::kInvalid:
      return send_json(r, 400, machine::refused_json(problems));
    case machine::PutResult::kStorage: break;
  }
  return send_error(r, 500, "storage");
}

const char* result_code(auth::Result result) {
  switch (result) {
    case auth::Result::kOk: return "ok";
    case auth::Result::kInvalidName: return "invalid_name";
    case auth::Result::kWeakPassword: return "weak_password";
    case auth::Result::kExists: return "exists";
    case auth::Result::kNotFound: return "not_found";
    case auth::Result::kTooMany: return "too_many_users";
    case auth::Result::kLastAdmin: return "last_admin";
    case auth::Result::kWrongPassword: return "wrong_password";
    case auth::Result::kStorage: return "storage";
  }
  return "error";
}

esp_err_t answer_user_result(httpd_req_t* r, auth::Result result) {
  if (result == auth::Result::kOk) return send_ok(r);
  return send_error(r, result == auth::Result::kNotFound ? 404 : (result == auth::Result::kExists || result == auth::Result::kLastAdmin) ? 409 : 422, result_code(result));
}

esp_err_t get_users(httpd_req_t* r) {
  Who who;
  if (!require(r, who, true, false)) return ESP_OK;
  return send_json(r, 200, store::users_json());
}

esp_err_t post_user(httpd_req_t* r) {
  Who who;
  if (!require(r, who, true, true)) return ESP_OK;
  json::Value in;
  if (!read_json(r, in)) return ESP_OK;
  const std::string role = in.string_or("role", "viewer");
  if (role != "admin" && role != "viewer") return send_error(r, 422, "invalid_role");
  if (!confirm_password(r, who, in.string_or(password_again::kField, ""))) return ESP_OK;   // a new user can answer every other question with its own password
  return answer_user_result(r, store::user_add(in.string_or("name", ""), in.string_or("password", ""), role == "admin" ? auth::Role::kAdmin : auth::Role::kViewer));
}

esp_err_t put_user(httpd_req_t* r, const std::string& name) {
  Who who;
  if (!require(r, who, true, true)) return ESP_OK;
  json::Value in;
  if (!read_json(r, in)) return ESP_OK;
  const std::string role = in.string_or("role", ""), password = in.string_or("password", "");
  // Everything is checked before anything is applied: a role is not changed and then the password refused.
  if (!role.empty() && role != "admin" && role != "viewer") return send_error(r, 422, "invalid_role");
  if (!password.empty() && !auth::valid_password(password)) return send_error(r, 422, "weak_password");
  if (password_again::needed_for_user(role, password) && !confirm_password(r, who, in.string_or(password_again::kField, ""))) return ESP_OK;
  if (!role.empty()) {
    const auth::Result result = store::user_set_role(name, role == "admin" ? auth::Role::kAdmin : auth::Role::kViewer);
    if (result != auth::Result::kOk) return answer_user_result(r, result);
  }
  if (!password.empty()) {
    const auth::Result result = store::user_set_password(name, password);
    if (result != auth::Result::kOk) return answer_user_result(r, result);
  }
  std::lock_guard<std::mutex> guard(g_lock);
  g_sessions.end_user(name);   // a changed password or role ends that user's sessions
  return send_ok(r);
}

esp_err_t delete_user(httpd_req_t* r, const std::string& name) {
  Who who;
  if (!require(r, who, true, true)) return ESP_OK;
  std::string body;
  if (!read_body(r, body)) return send_error(r, 413, "too_large");
  if (!confirm_password(r, who, password_in(body))) return ESP_OK;
  const auth::Result result = store::user_remove(name);
  if (result == auth::Result::kOk) { std::lock_guard<std::mutex> guard(g_lock); g_sessions.end_user(name); }
  return answer_user_result(r, result);
}

// Anyone signed in may change their own password, with the current one.
esp_err_t put_account(httpd_req_t* r) {
  Who who;
  if (!require(r, who, false, true)) return ESP_OK;
  json::Value in;
  if (!read_json(r, in)) return ESP_OK;
  // The current password is a guess that a stolen session could repeat: it is counted with the same limit as the sign-in.
  if (!confirm_password(r, who, in.string_or("current", ""))) return ESP_OK;
  const auth::Result result = store::user_set_password(who.user, in.string_or("password", ""));
  if (result != auth::Result::kOk) return answer_user_result(r, result);
  std::lock_guard<std::mutex> guard(g_lock);
  g_sessions.end_user(who.user);
  return send_ok(r);
}

esp_err_t post_reboot(httpd_req_t* r) {
  Who who;
  if (!require(r, who, true, true)) return ESP_OK;
  ESP_LOGI(kTag, "restart requested by \"%s\"", who.user.c_str());
  restart_after(1500);
  return send_ok(r);
}

// Boots the other firmware slot (ota_0 <-> ota_1): the way back to the version that ran before an update, or forward to the one just installed.
// The other slot must hold a firmware of this same node type, and setting it as the boot slot checks the whole image first.
esp_err_t post_ota_switch(httpd_req_t* r) {
  Who who;
  if (!require(r, who, true, true)) return ESP_OK;
  // A slot that is being written is not one to start (the panel is served by two servers, each with its own task).
  if (!github_update::begin_manual_write()) return send_error(r, 409, "ota_busy");
  struct Release { ~Release() { github_update::end_manual_write(); } } release;
  const esp_partition_t* other = esp_ota_get_next_update_partition(nullptr);
  esp_app_desc_t description{};
  if (other == nullptr || esp_ota_get_partition_description(other, &description) != ESP_OK) return send_error(r, 409, "slot_empty");
  if (std::strcmp(description.project_name, esp_app_get_description()->project_name) != 0) return send_error(r, 422, "wrong_firmware");
  if (const char* refused = upload_sig::judge_version(store::settings().machine.update.allow_unsigned_upload, description.version, esp_app_get_description()->version); *refused != '\0') return send_error(r, 409, refused);   // older or the same: only on the bench
  if (!nodeguard::image_board_ok(other, other->size)) return send_error(r, 422, "wrong_firmware");   // the image is for the other board of this project
  if (esp_ota_set_boot_partition(other) != ESP_OK) return send_error(r, 500, "ota_boot");
  ESP_LOGW(kTag, "boot slot changed to %s (firmware %s) by \"%s\"; restarting", other->label, description.version, who.user.c_str());
  json::Writer w;
  w.begin_object().field("ok", true).field("restart_required", true).field("slot", other->label).field("version", description.version).end_object();
  restart_after(1500);
  return send_json(r, 200, w.str());
}

esp_err_t post_factory_reset(httpd_req_t* r) {
  Who who;
  if (!require(r, who, true, true)) return ESP_OK;
  json::Value in;
  if (!read_json(r, in)) return ESP_OK;
  if (in.string_or("confirm", "") != "RESET") return send_error(r, 422, "confirm_required");
  if (!confirm_password(r, who, in.string_or(password_again::kField, ""))) return ESP_OK;   // it switches the stop input off and erases the users
  ESP_LOGW(kTag, "factory reset requested by \"%s\"", who.user.c_str());
  if (!store::factory_reset()) return send_error(r, 500, "storage");
  restart_after(1500);
  return send_ok(r, true);
}

esp_err_t get_log(httpd_req_t* r) {
  Who who;
  if (!require(r, who, false, false)) return ESP_OK;
  std::uint32_t from = 0;
  char query[48];
  if (httpd_req_get_url_query_str(r, query, sizeof query) == ESP_OK) {
    char value[16];
    if (httpd_query_key_value(query, "from", value, sizeof value) == ESP_OK) from = static_cast<std::uint32_t>(std::strtoul(value, nullptr, 10));
  }
  std::uint32_t next = 0;
  const std::string text = logbuf::read_from(from, next);
  json::Writer w;
  w.begin_object().field("next", static_cast<long long>(next)).field("text", text).end_object();
  return send_json(r, 200, w.str());
}

// The firmware update: the raw image as the body. The image is checked by the OTA machinery (its own hash) and by its project name
// before the boot partition changes; the new firmware must then come up and mark itself valid, or the boot loader goes back.
// Setting the time by hand (the browser sends its own clock), for a node with no time server. Admins only.
esp_err_t post_time(httpd_req_t* r) {
  Who who;
  if (!require(r, who, true, true)) return ESP_OK;
  json::Value in;
  if (!read_json(r, in)) return ESP_OK;
  const long long seconds = in.integer_or("epoch", -1, 0, 4102444800LL);
  if (seconds < 0 || !clocksync::set_unix(seconds)) return send_error(r, 422, "invalid_time");
  ESP_LOGI(kTag, "clock set by \"%s\"", who.user.c_str());
  return send_ok(r);
}

// The signature of the next uploaded image (the `.sig` of the release), sent just before it: kept a few minutes and used once (core/upload_sig.hpp).
upload_sig::Pending g_upload_signature;
std::mutex g_upload_signature_lock;

esp_err_t post_ota_signature(httpd_req_t* r) {
  Who who;
  if (!require(r, who, true, true)) return ESP_OK;
  const std::size_t total = r->content_len;
  if (total == 0 || total > release_sig::kMaxSignatureText) return send_error(r, 413, "bad_signature_file");
  std::string text(total, '\0');
  if (!take_body(r, text.data(), total)) return send_error(r, 400, "upload_interrupted");
  release_sig::Signature parsed;
  if (!release_sig::parse(text, parsed)) return send_error(r, 422, "bad_signature_file");
  { std::lock_guard<std::mutex> guard(g_upload_signature_lock); g_upload_signature.put(text, now_ms()); }
  return send_ok(r);
}

// The other slot while an image is written into it, for the upload of the panel and the update sent by the server. The slot cannot be started until the image is accepted
// (core/ota_slot.hpp), and whatever is not accepted is given up.
class SlotUpload {
 public:
  SlotUpload() {
    mbedtls_sha256_init(&sha_);
    mbedtls_sha256_starts(&sha_, 0);
    mbedtls_sha512_init(&sha512_);   // what the signature of the release covers (ssh-keygen hashes with SHA-512)
    mbedtls_sha512_starts(&sha512_, 0);
  }
  ~SlotUpload() {
    abort();
    mbedtls_sha256_free(&sha_);
    mbedtls_sha512_free(&sha512_);
  }
  SlotUpload(const SlotUpload&) = delete;
  SlotUpload& operator=(const SlotUpload&) = delete;

  server_update::Answer begin(std::size_t total) {
    target_ = esp_ota_get_next_update_partition(nullptr);
    if (target_ == nullptr) return {500, "no_partition"};
    esp_ota_handle_t handle = 0;
    if (esp_ota_begin(target_, total, &handle) != ESP_OK) return {500, "ota_begin"};
    flash_.emplace(SlotFlash{handle, target_});
    image_.emplace(*flash_);
    total_ = total;
    open_ = true;
    return {};
  }
  bool write(const std::uint8_t* data, std::size_t n) {
    if (!image_->write(data, n)) return false;
    mbedtls_sha256_update(&sha_, data, n);
    mbedtls_sha512_update(&sha512_, data, n);
    return true;
  }
  void abort() {
    if (open_) esp_ota_abort(flash_->handle);
    open_ = false;
  }
  // The checks of an image that has arrived whole, then it is set to boot. `declared` is the version the server said, or nullptr.
  server_update::Answer accept(const std::string& signature, bool allow_unsigned, const char* declared) {
    mbedtls_sha256_finish(&sha_, digest_);
    std::uint8_t digest512[64];
    mbedtls_sha512_finish(&sha512_, digest512);
    // the signature of the key of the releases over the image: without it the slot is left as it was and nothing is set to boot
    if (const char* refused = upload_sig::judge(allow_unsigned, signature, digest512, digest_); *refused != '\0') return {422, refused};
    if (!image_->commit()) return {500, "ota_write"};
    open_ = false;   // esp_ota_end takes the handle whatever it answers
    if (esp_ota_end(flash_->handle) != ESP_OK) return {422, "image_invalid"};
    if (esp_ota_get_partition_description(target_, &description_) != ESP_OK || std::strcmp(description_.project_name, esp_app_get_description()->project_name) != 0) return {422, "wrong_firmware"};
    if (!nodeguard::image_board_ok(target_, total_)) return {422, "wrong_firmware"};   // the image is for the other board of this project
    if (declared != nullptr && std::strcmp(description_.version, declared) != 0) return {422, "version_mismatch"};
    if (const char* refused = upload_sig::judge_version(allow_unsigned, description_.version, esp_app_get_description()->version); *refused != '\0') return {409, refused};   // older or the same: only on the bench
    if (esp_ota_set_boot_partition(target_) != ESP_OK) return {500, "ota_boot"};
    image_->keep();
    return {};
  }
  const char* version() const { return description_.version; }
  const char* label() const { return target_->label; }
  std::string sha256_text() const { return auth::to_hex(digest_, sizeof digest_); }

 private:
  const esp_partition_t* target_ = nullptr;
  std::optional<SlotFlash> flash_;
  std::optional<ota::SlotImage<SlotFlash>> image_;   // declared after the flash it writes: it goes first
  mbedtls_sha256_context sha_;
  mbedtls_sha512_context sha512_;
  std::uint8_t digest_[32] = {};
  esp_app_desc_t description_{};
  std::size_t total_ = 0;
  bool open_ = false;
};

std::uint8_t g_ota_chunk[2048];   // used by the one writer of the slot (github_update::begin_manual_write)

esp_err_t post_ota(httpd_req_t* r) {
  Who who;
  if (!require(r, who, true, true)) return ESP_OK;
  std::string signature;   // taken now, so an old one is never used for a later image
  { std::lock_guard<std::mutex> guard(g_upload_signature_lock); signature = g_upload_signature.take(now_ms()); }
  const bool allow_unsigned = store::settings().machine.update.allow_unsigned_upload;
  if (signature.empty() && !allow_unsigned) return send_error(r, 422, "upload_no_signature");   // refused before a byte of the slot is written
  const FirmwareWrite writing;   // an allocation that fails while the image is written aborts instead of restarting (core/node_guard.hpp)
  // One writer of the slot at a time: an installation from GitHub, a copy of the slot or another upload would write the same flash.
  if (!github_update::begin_manual_write()) return send_error(r, 409, "ota_busy");
  struct Release { ~Release() { github_update::end_manual_write(); } } release;
  const std::size_t total = r->content_len;
  if (total < 100 * 1024 || total > kMaxFirmware) return send_error(r, 413, "bad_size");
  SlotUpload slot;
  if (const server_update::Answer a = slot.begin(total); !a.ok()) return send_error(r, a.code, a.error);
  std::size_t got = 0;
  bool first = true;
  std::int64_t last_chunk_us = esp_timer_get_time();
  while (got < total) {
    const int n = receive_body(r, reinterpret_cast<char*>(g_ota_chunk), sizeof g_ota_chunk < total - got ? sizeof g_ota_chunk : total - got);
    if (n == 0) { if (esp_timer_get_time() - last_chunk_us > 15000000) { abandon_body(r); return send_error(r, 408, "upload_stalled"); } continue; }
    last_chunk_us = esp_timer_get_time();
    if (n < 0) return send_error(r, 400, "upload_interrupted");
    if (first) {
      first = false;
      if (g_ota_chunk[0] != 0xE9) return send_error(r, 422, "not_firmware");   // the magic byte of an ESP32 image
    }
    if (!slot.write(g_ota_chunk, static_cast<std::size_t>(n))) return send_error(r, 500, "ota_write");
    got += static_cast<std::size_t>(n);
  }
  if (const server_update::Answer a = slot.accept(signature, allow_unsigned, nullptr); !a.ok()) {
    ESP_LOGE(kTag, "an uploaded image by \"%s\" was refused: %s", who.user.c_str(), a.error);
    return send_error(r, a.code, a.error);
  }
  if (signature.empty()) ESP_LOGW(kTag, "an image without a signature is installed: the bench setting machine.update.allow_unsigned_upload is on");
  ESP_LOGW(kTag, "firmware %s (%u bytes) installed in %s by \"%s\"; restarting", slot.version(), static_cast<unsigned>(total), slot.label(), who.user.c_str());
  json::Writer w;
  w.begin_object().field("ok", true).field("restart_required", true).field("version", slot.version()).field("bytes", static_cast<long long>(total)).field("sha256", slot.sha256_text()).end_object();
  restart_after(2000);
  return send_json(r, 200, w.str());
}

// ---- the firmware sent by EH3D-SERVER (core/server_update.hpp) ----------------------------------------------------------------------
// No login and no cookie: the proof of the key is what lets a request in. Off from the factory.
esp_err_t get_server_update(httpd_req_t* r) {
  const config::UpdateSetting setting = store::settings().machine.update;
  const bool enabled = setting.server_enabled && server_update::valid_key(setting.server_key);
  std::uint8_t bytes[server_update::kNonceBytes];
  random_bytes(bytes, sizeof bytes);
  const std::string nonce = auth::to_hex(bytes, sizeof bytes);
  if (enabled) {
    std::lock_guard<std::mutex> guard(g_lock);
    g_nonces.put(nonce, now_ms());
  }
  json::Writer w;
  w.begin_object().field("protocol", server_update::kProtocol).field("product", esp_app_get_description()->project_name).field("board", board::kId)
      .field("version", esp_app_get_description()->version).field("enabled", enabled).field("nonce", nonce).end_object();
  return send_json(r, 200, w.str());
}

// The node as core/server_update.hpp sees it while one request of the server is answered.
struct ServerNode {
  httpd_req_t* r;
  config::UpdateSetting setting = store::settings().machine.update;
  std::uint32_t source = source_of(r);
  mbedtls_sha256_context body{};
  std::optional<SlotUpload> slot{};
  bool writing = false;

  explicit ServerNode(httpd_req_t* request) : r(request) {
    mbedtls_sha256_init(&body);
    mbedtls_sha256_starts(&body, 0);
  }
  ~ServerNode() { mbedtls_sha256_free(&body); }
  ServerNode(const ServerNode&) = delete;
  ServerNode& operator=(const ServerNode&) = delete;

  bool enabled() const { return setting.server_enabled; }
  std::string key() const { return setting.server_key; }
  const char* product() const { return esp_app_get_description()->project_name; }
  const char* board() const { return board::kId; }
  std::string running_version() const { return esp_app_get_description()->version; }
  std::size_t max_image() const { return kMaxFirmware; }
  bool machine_busy() const { return link_state().armed || link_state().draining; }
  bool writer_busy() const { return github_update::slot_write_busy(); }
  bool claim_writer() {
    if (!github_update::begin_manual_write()) return false;
    nodeguard::note_firmware_write(true);
    writing = true;
    return true;
  }
  void release_writer() {
    slot.reset();
    if (!writing) return;
    writing = false;
    nodeguard::note_firmware_write(false);
    github_update::end_manual_write();
  }
  bool take_nonce(const std::string& nonce) {
    std::lock_guard<std::mutex> guard(g_lock);
    return g_nonces.take(nonce, ::eh3d::web::now_ms());
  }
  bool brake_allows() const {
    std::lock_guard<std::mutex> guard(g_lock);
    return g_update_throttle.allowed(source, ::eh3d::web::now_ms()) && g_update_throttle.minute_allowed(::eh3d::web::now_ms());
  }
  void wrong_proof() {
    std::lock_guard<std::mutex> guard(g_lock);
    g_update_throttle.failure(source, ::eh3d::web::now_ms());
    g_update_throttle.minute_failure(::eh3d::web::now_ms());
  }
  std::uint64_t now_ms() const { return ::eh3d::web::now_ms(); }
  int read(std::uint8_t* to, std::size_t want) { return receive_body(r, reinterpret_cast<char*>(to), want); }
  void hash_body(const std::uint8_t* data, std::size_t n) { mbedtls_sha256_update(&body, data, n); }
  std::string body_hash() {
    std::uint8_t digest[32];
    mbedtls_sha256_finish(&body, digest);
    return auth::to_hex(digest, sizeof digest);
  }
  server_update::Answer slot_begin(std::size_t total) {
    slot.emplace();
    return slot->begin(total);
  }
  bool slot_write(const std::uint8_t* data, std::size_t n) { return slot->write(data, n); }
  void slot_abort() { slot->abort(); }
  server_update::Answer slot_accept(const std::string& signature, const std::string& version) { return slot->accept(signature, false, version.c_str()); }   // never the bench setting
};

esp_err_t post_server_update(httpd_req_t* r) {
  if (r->content_len > kMaxFirmware + release_sig::kMaxSignatureText) {
    abandon_body(r);   // no image is this big: nothing of it is read
    return send_error(r, 413, "bad_size");
  }
  server_update::Request request;
  request.content_length = r->content_len;
  request.nonce = header(r, "X-EH3D-Nonce");
  request.version = header(r, "X-EH3D-Version");
  request.signature_bytes = header(r, "X-EH3D-Signature-Bytes");
  request.sha256 = header(r, "X-EH3D-Sha256");
  request.mac = header(r, "X-EH3D-Mac");
  const std::unique_ptr<ServerNode> node(new (std::nothrow) ServerNode(r));
  if (!node) return send_error(r, 503, "no_memory");
  const server_update::Answer answer = server_update::install(*node, request, g_ota_chunk, sizeof g_ota_chunk);
  if (!answer.ok()) {
    ESP_LOGE(kTag, "an update sent by the server was refused: %s", answer.error);
    return send_error(r, answer.code, answer.error);
  }
  ESP_LOGW(kTag, "firmware %s installed by the server; restarting", request.version.c_str());
  json::Writer w;
  w.begin_object().field("ok", true).end_object();
  restart_after(2000);
  return send_json(r, 200, w.str());
}

// ---- the firmware from GitHub and the copy of a slot ----------------------------------------------------------------------------------------
// The repository the releases are read from and the name its images start with. Which file of a release is this board's image is core/release_assets.hpp's.
constexpr const char* kReleaseRepo = "JuanenRac/EH3D-NODE-BUNGARD";
constexpr const char* kReleaseImage = "eh3d-node-bungard";

esp_err_t get_ota_copy(httpd_req_t* r) {
  Who who;
  if (!require(r, who, true, false)) return ESP_OK;
  const github_update::CopyProgress p = github_update::copy_progress();
  json::Writer w;
  w.begin_object().field("state", p.state).field("done", static_cast<long long>(p.done)).field("total", static_cast<long long>(p.total)).field("error", p.error).field("version", p.version).end_object();
  return send_json(r, 200, w.str());
}

// Copies the firmware that runs into the other slot, so both hold the same version. Nothing is switched and the node does not restart.
esp_err_t post_ota_copy(httpd_req_t* r) {
  Who who;
  if (!require(r, who, true, true)) return ESP_OK;
  if (!github_update::start_copy()) return send_error(r, 409, "ota_busy");
  ESP_LOGW(kTag, "copy of the running firmware to the other slot, started by \"%s\"", who.user.c_str());
  json::Writer w;
  w.begin_object().field("ok", true).field("started", true).end_object();
  return send_json(r, 200, w.str());
}

// The restart after an installation from GitHub is scheduled by a timer of its own, not only when the panel asks how far it is: with the browser closed the new image would be set to boot and
// the node would go on with the old one until the next restart of any kind.
std::atomic<bool> g_ota_restart_scheduled{false};
void watch_install(void*) {
  const github_update::Progress p = github_update::progress();
  if (p.state == "done" && !g_ota_restart_scheduled) { g_ota_restart_scheduled = true; restart_after(2500); }
}
void start_install_watch() {
  static std::mutex watch_lock;
  std::lock_guard<std::mutex> guard(watch_lock);
  static esp_timer_handle_t timer = nullptr;
  if (timer == nullptr) {
    esp_timer_create_args_t args{};
    args.callback = &watch_install;
    args.name = "ota-watch";
    if (esp_timer_create(&args, &timer) != ESP_OK) return;
  }
  esp_timer_stop(timer);
  esp_timer_start_periodic(timer, 1000000ULL);   // it keeps looking: a new installation starts it again, and a restart ends it
}

// The look for a newer release runs in a task of its own (a TLS request to GitHub takes seconds): POST starts it, GET says how it stands.
esp_err_t post_ota_check(httpd_req_t* r) {
  Who who;
  if (!require(r, who, true, true)) return ESP_OK;
  if (!github_update::start_check(kReleaseRepo, kReleaseImage, board::kId)) return send_error(r, 409, "ota_busy");
  json::Writer w;
  w.begin_object().field("ok", true).field("started", true).end_object();
  return send_json(r, 200, w.str());
}

esp_err_t get_ota_check(httpd_req_t* r) {
  Who who;
  if (!require(r, who, true, false)) return ESP_OK;
  const github_update::CheckProgress progress = github_update::check_progress();
  json::Writer w;
  w.begin_object().field("state", progress.state).field("ok", progress.state == "done");
  if (progress.state == "done") w.field("current_version", esp_app_get_description()->version).field("latest_version", progress.result.latest_version).field("update_available", progress.result.update_available);
  else if (progress.state == "failed") w.field("error", progress.result.error);
  w.end_object();
  return send_json(r, 200, w.str());
}

// The install runs in a task of its own (the download takes a while): this only starts it and the panel asks how far it is.
esp_err_t post_ota_install(httpd_req_t* r) {
  Who who;
  if (!require(r, who, true, true)) return ESP_OK;
  if (!github_update::start_latest(kReleaseRepo, kReleaseImage, board::kId)) return send_error(r, 409, "ota_busy");
  ESP_LOGW(kTag, "installing the newest firmware from GitHub, started by \"%s\"", who.user.c_str());
  g_ota_restart_scheduled = false;
  start_install_watch();
  json::Writer w;
  w.begin_object().field("ok", true).field("started", true).end_object();
  return send_json(r, 200, w.str());
}

esp_err_t get_ota_progress(httpd_req_t* r) {
  Who who;
  if (!require(r, who, true, false)) return ESP_OK;
  const github_update::Progress p = github_update::progress();
  // Once the new image is set to boot the node restarts, a moment after the panel has been told.
  if (p.state == "done" && !g_ota_restart_scheduled) { g_ota_restart_scheduled = true; restart_after(2500); }
  json::Writer w;
  w.begin_object().field("state", p.state).field("got", static_cast<long long>(p.got)).field("total", static_cast<long long>(p.total));
  if (!p.error.empty()) w.field("error", p.error);
  if (!p.version.empty()) w.field("version", p.version);
  w.end_object();
  return send_json(r, 200, w.str());
}

// ---- dispatch -----------------------------------------------------------------------------------------------------------------------

esp_err_t api_handler(httpd_req_t* r) {
  const std::string uri = r->uri;
  const std::string path = uri.substr(0, uri.find('?'));
  const std::string prefix = "/api/v1/";
  if (path.compare(0, prefix.size(), prefix) != 0) return send_error(r, 404, "not_found");
  const std::string route = path.substr(prefix.size());
  const int method = r->method;
  // The panel is for the house (or a VPN into it): a request from another network is refused, except the public look at the node's identity. A port opened by mistake on the router
  // therefore does not let the Internet try passwords here.
  if (!(method == HTTP_GET && route == "session") && !adminsrc::allowed(source_of(r), store::settings().admin_sources)) return send_error(r, 403, "outside_network");
  // In https mode the routes of the server update, which ask for the key of the node, never answer over plain HTTP, not even when the HTTPS server could not start.
  if ((route == "server-update" || route == "server-update/image") && webpolicy::http_redirects(g_started_with.web) && !is_tls(r)) return send_error(r, 403, "https_required");
  if (method == HTTP_GET) {
    if (route == "session") return get_session(r);
    if (route == "server-update") return get_server_update(r);
    if (route == "status") return get_status(r);
    if (route == "wifi/scan") return get_wifi_scan(r);
    if (route == "config") return get_config(r);
    if (route == "machine") return get_machine(r);
    if (route == "machine/status") return get_machine_status(r);
    if (route == "machine/pins") return get_machine_pins(r);
    if (route == "users") return get_users(r);
    if (route == "ota/progress") return get_ota_progress(r);
    if (route == "ota/copy") return get_ota_copy(r);
    if (route == "ota/check") return get_ota_check(r);
    if (route == "log") return get_log(r);
  } else if (method == HTTP_POST) {
    if (route == "server-update/image") return post_server_update(r);
    if (route == "setup") return post_setup(r);
    if (route == "login") return post_login(r);
    if (route == "logout") return post_logout(r);
    if (route == "users") return post_user(r);
    if (route == "config/export") return post_config_export(r);
    if (route == "reboot") return post_reboot(r);
    if (route == "factory-reset") return post_factory_reset(r);
    if (route == "ota") return post_ota(r);
    if (route == "ota/signature") return post_ota_signature(r);
    if (route == "ota/switch") return post_ota_switch(r);
    if (route == "ota/copy") return post_ota_copy(r);
    if (route == "ota/install") return post_ota_install(r);
    if (route == "ota/check") return post_ota_check(r);
    if (route == "machine/stop") return post_machine_stop(r);
    if (route == "time") return post_time(r);
  } else if (method == HTTP_PUT) {
    if (route == "config") return put_config(r);
    if (route == "machine") return put_machine(r);
    if (route == "account") return put_account(r);
    if (route.compare(0, 6, "users/") == 0) return put_user(r, route.substr(6));
  } else if (method == HTTP_DELETE) {
    if (route.compare(0, 6, "users/") == 0) return delete_user(r, route.substr(6));
  }
  return send_error(r, 404, "not_found");
}

esp_err_t page_handler(httpd_req_t* r) {
  const std::string uri = r->uri;
  if (uri == "/app.js") return send_asset(r, app_js_gz_start, app_js_gz_end, "text/javascript");
  if (uri == "/style.css") return send_asset(r, style_css_gz_start, style_css_gz_end, "text/css");
  return send_asset(r, index_html_gz_start, index_html_gz_end, "text/html");
}

// In https mode the plain-HTTP port only sends the browser to the same address over HTTPS.
esp_err_t redirect_handler(httpd_req_t* r) {
  const std::string location = webpolicy::redirect_location(header(r, "Host"), r->uri);
  if (location.empty()) return send_error(r, 400, "bad_host");
  httpd_resp_set_status(r, "308 Permanent Redirect");
  httpd_resp_set_hdr(r, "Location", location.c_str());
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  return httpd_resp_send(r, nullptr, 0);
}

template <esp_err_t (*Handler)(httpd_req_t*)>
esp_err_t bounded(httpd_req_t* r) {
  t_body_read = 0;
  const esp_err_t result = Handler(r);
  if (result == ESP_OK) finish_body(r);   // after ESP_FAIL the server closes the connection without reading it
  return result;
}

void register_handlers(httpd_handle_t server, bool redirect_only) {
  const httpd_method_t methods[] = {HTTP_GET, HTTP_POST, HTTP_PUT, HTTP_DELETE};
  if (redirect_only) {
    for (httpd_method_t method : methods) {
      httpd_uri_t any{};
      any.uri = "/*";
      any.method = method;
      any.handler = bounded<redirect_handler>;
      httpd_register_uri_handler(server, &any);
    }
    return;
  }
  for (httpd_method_t method : methods) {
    httpd_uri_t api{};
    api.uri = "/api/*";
    api.method = method;
    api.handler = bounded<api_handler>;
    httpd_register_uri_handler(server, &api);
  }
  for (const char* path : {"/", "/app.js", "/style.css"}) {
    httpd_uri_t page{};
    page.uri = path;
    page.method = HTTP_GET;
    page.handler = bounded<page_handler>;
    httpd_register_uri_handler(server, &page);
  }
}

std::atomic<bool> g_restart_cannot_wait{false};

// A restart waits while the machine is armed (a periodic restart, the guard's own): it would cut a move in the middle. It is tried again in five seconds.
void restart_now(void*) {
  if (!g_restart_cannot_wait && (link_state().armed || link_state().draining)) { restart_after(5000); return; }
  network::disconnect_before_restart();
  esp_restart();
}
}  // namespace

void restart_despite_the_machine(unsigned delay_ms) {
  g_restart_cannot_wait = true;
  restart_after(delay_ms);
}

void restart_after(unsigned delay_ms) {
  static std::mutex timer_lock;   // two handlers may ask at once: the timer is made once and started by one of them at a time
  std::lock_guard<std::mutex> guard(timer_lock);
  static esp_timer_handle_t timer = nullptr;
  if (timer == nullptr) {
    esp_timer_create_args_t args{};
    args.callback = &restart_now;
    args.name = "restart";
    if (esp_timer_create(&args, &timer) != ESP_OK) { esp_restart(); return; }
  }
  esp_timer_stop(timer);
  esp_timer_start_once(timer, static_cast<std::uint64_t>(delay_ms) * 1000ULL);
}

TlsStatus tls_status() {
  TlsStatus s;
  s.mode = to_text(g_started_with.web);
  s.running = g_tls_server != nullptr;
  s.fingerprint = g_material.sha256;
  return s;
}

bool start(const config::Settings& settings) {
  g_started_with = settings;
  const bool tls_wanted = webpolicy::serves_https(settings.web);
  const bool redirect = webpolicy::http_redirects(settings.web);
  bool tls_ok = false;
  if (tls_wanted) {
    // The certificate is made the first time (a second or two) and kept; without one the node falls back to plain HTTP rather than lose its panel.
    if (tlscert::load_or_create(settings.node_id, g_material)) {
      httpd_ssl_config_t ssl = HTTPD_SSL_CONFIG_DEFAULT();
      ssl.httpd.stack_size = 10240;
      ssl.httpd.max_uri_handlers = 12;
      ssl.httpd.max_open_sockets = 4;
      ssl.httpd.lru_purge_enable = true;
      ssl.httpd.open_fn = nodeguard::http_open_gate;   // no new connection while the internal memory is short (the guard)
      ssl.httpd.recv_wait_timeout = 10;
      ssl.httpd.send_wait_timeout = 10;
      ssl.httpd.ctrl_port = 32769;   // the plain server keeps the default control port
      ssl.httpd.uri_match_fn = httpd_uri_match_wildcard;
      ssl.servercert = reinterpret_cast<const uint8_t*>(g_material.certificate_pem.data());
      ssl.servercert_len = g_material.certificate_pem.size();
      ssl.prvtkey_pem = reinterpret_cast<const uint8_t*>(g_material.key_pem.data());
      ssl.prvtkey_len = g_material.key_pem.size();
      if (httpd_ssl_start(&g_tls_server, &ssl) == ESP_OK) {
        register_handlers(g_tls_server, false);
        tls_ok = true;
        ESP_LOGI(kTag, "the panel is also on port 443 (HTTPS), certificate SHA-256 %s", g_material.sha256.c_str());
      } else {
        g_tls_server = nullptr;
        ESP_LOGE(kTag, "the HTTPS server could not be started: the panel stays on plain HTTP");
      }
    }
  }
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.stack_size = 10240;
  config.max_uri_handlers = 12;
  config.max_open_sockets = 4;
  config.lru_purge_enable = true;
  config.open_fn = nodeguard::http_open_gate;   // no new connection while the internal memory is short (the guard)
  config.recv_wait_timeout = 10;
  config.send_wait_timeout = 10;
  config.uri_match_fn = httpd_uri_match_wildcard;
  if (httpd_start(&g_server, &config) != ESP_OK) { ESP_LOGE(kTag, "the web server could not be started"); return tls_ok; }
  register_handlers(g_server, redirect && tls_ok);   // never a redirect to a server that is not there
  ESP_LOGI(kTag, "the panel is on port 80%s", redirect && tls_ok ? " (it sends the browser to HTTPS)" : "");
  return true;
}

}  // namespace eh3d::web
