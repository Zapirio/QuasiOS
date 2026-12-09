// The certificates of the board's HTTPS calls (BTC etc., Weather, Traffic, Telegram, the update,
// Q Automate's calls out, the prices of the apps): who the board trusts, so nobody in the middle
// can pretend to be the site.
// The framework keeps the whole list of the world's roots in the firmware (~67 KB, the Mozilla
// list). QuasiOS keeps only a few (gz/certs.h, ~7 KB, made by tools/certs.py: the ones of the sites
// it calls by itself and the most common ones); the whole list can stay on the microSD
// (/.sys/certs/roots.bin, saved by the NAS page: Settings > System).
// How: these functions take the place of the framework's ones (esp_crt_bundle_*, the same names:
// the linker takes them and leaves the framework's list out). A call checks the site's chain
// against the built-in roots and the ones found on the card. A root that is in neither: the call
// fails and leaves its name here; the main loop (the microSD shares the SPI bus with the screen:
// never from the call's task) looks for it on the card, reading one entry at a time, and keeps it
// in RAM (~0.3-0.7 KB each, at most 8): the next try works. Q Automate tries once more by itself.
// Included by netgate.h (QuasiOS, and QuasiOS-BT through nasdata.h: the prices the apps ask).
#pragma once
#include <Arduino.h>
#include <SD.h>
#include <atomic>
#include "mbedtls/ssl.h"
#include "mbedtls/x509_crt.h"
#include "mbedtls/pk.h"
#include "mbedtls/md.h"
#include "esp_crt_bundle.h"
#include "gz/certs.h"   // CERTS_BUILTIN (tools/certs.py)

namespace certs {

static const char *PATH = "/.sys/certs/roots.bin";
static const char *DIR = "/.sys/certs";

// the roots found on the card: filled by the main loop, read by the calls' tasks (only added, never
// changed: the count is published after the entry is complete)
struct Root { uint8_t *name, *key; uint16_t nl, kl; };
static Root found[8];
static std::atomic<int> nFound{0};
// the root a call missed (its subject), for the main loop to look for
static uint8_t wantName[512];
static uint16_t wantLen = 0;
static std::atomic<bool> want{false};
static String lastMiss;                   // the name of the last root not found anywhere ("" = none)
static uint32_t lookedAt = 0;              // millis() of the last search on the card

static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint16_t rd16(const uint8_t *p) { return p[0] | p[1] << 8; }

// the child's signature made by this root's key?
static bool signedBy(mbedtls_x509_crt *c, const uint8_t *key, size_t kl) {
  mbedtls_pk_context pk;
  mbedtls_pk_init(&pk);
  unsigned char hash[MBEDTLS_MD_MAX_SIZE];
  const mbedtls_md_info_t *md = mbedtls_md_info_from_type(c->MBEDTLS_PRIVATE(sig_md));
  int r = md ? mbedtls_pk_parse_public_key(&pk, key, kl) : -1;
  if (!r && !mbedtls_pk_can_do(&pk, c->MBEDTLS_PRIVATE(sig_pk))) r = -1;
  if (!r) r = mbedtls_md(md, c->tbs.p, c->tbs.len, hash);
  if (!r) r = mbedtls_pk_verify_ext(c->MBEDTLS_PRIVATE(sig_pk), c->MBEDTLS_PRIVATE(sig_opts), &pk, c->MBEDTLS_PRIVATE(sig_md),
                                    hash, mbedtls_md_get_size(md), c->MBEDTLS_PRIVATE(sig).p, c->MBEDTLS_PRIVATE(sig).len);
  mbedtls_pk_free(&pk);
  return r == 0;
}
static bool inList(const uint8_t *b, size_t len, mbedtls_x509_crt *c) {
  if (!b || len < 4) return false;
  uint32_t n = rd32(b) / 4;
  for (uint32_t i = 0; i < n && 4 * i + 4 <= len; i++) {
    uint32_t o = rd32(b + 4 * i);
    if (o + 4 > len) break;
    uint16_t nl = rd16(b + o), kl = rd16(b + o + 2);
    if (o + 4 + nl + kl > len) break;
    if (nl == c->issuer_raw.len && !memcmp(b + o + 4, c->issuer_raw.p, nl) && signedBy(c, b + o + 4 + nl, kl)) return true;
  }
  return false;
}
static const uint8_t *userList = nullptr;  // esp_crt_bundle_set(): a list given by a library, checked too
static size_t userLen = 0;

// mbedtls asks this for each certificate of the chain; the one at the top (its issuer not in the
// chain) comes "not trusted": trusted if a root we know signed it
static int verify(void *, mbedtls_x509_crt *c, int, uint32_t *flags) {
  if ((*flags & ~MBEDTLS_X509_BADCERT_BAD_MD) != MBEDTLS_X509_BADCERT_NOT_TRUSTED) return 0;
  bool ok = inList(CERTS_BUILTIN, CERTS_BUILTIN_LEN, c) || inList(userList, userLen, c);
  for (int i = 0, n = nFound.load(std::memory_order_acquire); !ok && i < n; i++)
    ok = found[i].nl == c->issuer_raw.len && !memcmp(found[i].name, c->issuer_raw.p, found[i].nl) && signedBy(c, found[i].key, found[i].kl);
  if (ok) { *flags = 0; return 0; }
  if (!want.load() && c->issuer_raw.len <= sizeof wantName) {   // for the main loop to look for it
    memcpy(wantName, c->issuer_raw.p, c->issuer_raw.len);
    wantLen = c->issuer_raw.len;
    want.store(true, std::memory_order_release);
  }
  return 0;   // still "not trusted": the call fails
}

static String cnOf(const uint8_t *name, size_t nl) {   // the root's common name (2.5.4.3) or organization, for the messages
  for (uint8_t oid : {(uint8_t)3, (uint8_t)10})
    for (size_t i = nl >= 5 ? nl - 5 : 0; i-- > 0;)     // OID 55 04 xx, the string's tag, its length, the text
      if (name[i] == 0x55 && name[i + 1] == 0x04 && name[i + 2] == oid && i + 5 + name[i + 4] <= nl) {
        String t;
        for (int k = 0; k < name[i + 4]; k++) t += (char)name[i + 5 + k];
        return t;
      }
  return "?";
}

// the main loop: the missed root, looked for on the card. true = found (try the call again)
static bool lookup() {
  if (!want.load(std::memory_order_acquire)) return false;
  bool got = false;
  String who = cnOf(wantName, wantLen);
  File f = sdOk ? SD.open(PATH, "r") : File();
  if (f && f.size() > 8 && nFound.load() < 8) {
    uint8_t h[4];
    uint32_t size = f.size(), n = f.read(h, 4) == 4 ? rd32(h) / 4 : 0;
    for (uint32_t i = 0; i < n && i < 400 && !got; i++) {
      uint32_t o;
      if (!f.seek(4 * i) || f.read(h, 4) != 4 || (o = rd32(h)) + 4 > size || !f.seek(o) || f.read(h, 4) != 4) break;
      uint16_t nl = rd16(h), kl = rd16(h + 2);
      if (nl != wantLen || o + 4 + nl + kl > size || kl > 2048) continue;
      uint8_t *nm = (uint8_t *)malloc(nl), *k = (uint8_t *)malloc(kl);
      if (nm && k && f.read(nm, nl) == nl && !memcmp(nm, wantName, nl) && f.read(k, kl) == kl) {
        int at = nFound.load();
        found[at] = {nm, k, nl, kl};
        nFound.store(at + 1, std::memory_order_release);
        got = true;
      } else { free(nm); free(k); }
    }
  }
  if (f) f.close();
  lastMiss = got ? String("") : who;
  lookedAt = millis() | 1;
  Serial.printf("certs: %s %s\n", who.c_str(), got ? "found on the microSD" : "not on the microSD");
  want.store(false);
  return got;
}
static void tick() { if (want.load()) lookup(); }
// why a call failed, in words, if it was the certificate (for the history of Q Automate)
static String why() {
  if (!lastMiss.length()) return "";
  return "the site's certificate (" + lastMiss + ") is not among the board's: " +
         (sdOk && SD.exists(PATH) ? "not even in the list on the microSD" : "save the list on the microSD (Settings > System)");
}
static bool onCard() { return sdOk && SD.exists(PATH); }

// a list sent by the NAS page, checked: the table, every entry inside the file
static bool validFile(File &f) {
  uint32_t size = f.size();
  uint8_t h[4];
  if (size < 8 || size > 262144 || !f.seek(0) || f.read(h, 4) != 4) return false;
  uint32_t n = rd32(h) / 4;
  if (!n || n > 1000 || 4 * n >= size) return false;
  for (uint32_t i = 0; i < n; i++) {
    uint32_t o;
    if (!f.seek(4 * i) || f.read(h, 4) != 4 || (o = rd32(h)) < 4 * n || o + 4 > size || !f.seek(o) || f.read(h, 4) != 4) return false;
    if (o + 4 + rd16(h) + rd16(h + 2) > size) return false;
  }
  return true;
}

}  // namespace certs

// ---- in place of the framework's (mbedtls/esp_crt_bundle): NetworkClientSecure::useBuiltinCACertBundle() comes here
static mbedtls_x509_crt certsDummy;   // only so that mbedtls has "a CA chain": the real check is certs::verify
extern "C" esp_err_t esp_crt_bundle_attach(void *conf) {
  static bool init = false;
  if (!init) { mbedtls_x509_crt_init(&certsDummy); init = true; }
  mbedtls_ssl_config *c = (mbedtls_ssl_config *)conf;
  if (!c) return ESP_ERR_INVALID_ARG;
  mbedtls_ssl_conf_ca_chain(c, &certsDummy, nullptr);
  mbedtls_ssl_conf_verify(c, certs::verify, nullptr);
  return ESP_OK;
}
extern "C" void esp_crt_bundle_detach(mbedtls_ssl_config *conf) { if (conf) mbedtls_ssl_conf_verify(conf, nullptr, nullptr); }
extern "C" esp_err_t esp_crt_bundle_set(const uint8_t *b, size_t n) { certs::userList = b; certs::userLen = n; return ESP_OK; }
extern "C" bool esp_crt_bundle_in_use(const mbedtls_x509_crt *ca) { return ca == &certsDummy; }
