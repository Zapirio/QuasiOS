// One call to the internet over HTTPS at a time, for the whole of QuasiOS: BTC etc. (market.h),
// Weather (weather.h), Traffic (traffic.h), Q Automate's calls out (autom.h), the firmware
// update (fwupdate.h), the prices script apps ask (nasdata.h).
// A TLS connection takes some 40-50 KB of RAM for a few seconds (the whole download, for an
// update): two at once could leave the NAS without memory, and some allocations stop the board
// when they fail. So whoever wants to call asks take() first. It says yes only when:
//   - nobody else is calling;
//   - the memory is there, with a margin: a free block of 50 KB for TLS, and 80 KB free in all,
//     so the NAS and its pages keep ~30 KB while the call runs;
//   - nobody has been waiting longer (turns: one that keeps asking for a while is not passed
//     over by one that asks often).
// Otherwise the caller simply asks again later (at its next tick): nothing is lost. give() at the
// end of the call, also from the call's own task (the owner is an atomic).
#pragma once
#include <Arduino.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include "certs.h"   // whom the HTTPS calls trust: a few roots built in, the rest on the microSD
#include <atomic>

namespace netgate {

enum Who : uint8_t { NONE, MKT, WX, AUTO, FW, TRF, APPS, N };
static const char *NAMES[N] = {"", "BTC etc.", "Weather", "Q Automate", "Firmware Update", "Traffic", "An app (prices)"};
static std::atomic<uint8_t> owner{NONE};
static uint32_t since[N], last[N];       // when each one started waiting, and last asked (main loop only)
static uint32_t lowAt = 0;               // the last time a call waited for memory
static const uint32_t BLOCK = 50000, FREE = 80000;

static bool memOk() { return ESP.getMaxAllocHeap() >= BLOCK && ESP.getFreeHeap() >= FREE; }

static bool take(uint8_t who) {
  if (who == NONE || who >= N) return false;
  uint32_t now = millis();
  if (!since[who] || now - last[who] > 3000) since[who] = now | 1;   // a new wait
  last[who] = now;
  for (int k = 1; k < N; k++)              // one waiting longer, and still asking, goes first
    if (k != who && since[k] && now - last[k] < 3000 && (int32_t)(since[who] - since[k]) > 0) return false;
  if (!memOk()) { lowAt = now | 1; return false; }
  uint8_t z = NONE;
  if (!owner.compare_exchange_strong(z, who)) return false;
  since[who] = 0;
  return true;
}
// For a call made right away by the main loop (the update's check, the download): asks again
// for up to `ms` while the call running finishes (it runs in its own task).
static bool takeWait(uint8_t who, uint32_t ms) {
  uint32_t t0 = millis();
  while (!take(who)) {
    if (millis() - t0 >= ms) return false;
    delay(25);
  }
  return true;
}
static void give(uint8_t who) { uint8_t w = who; owner.compare_exchange_strong(w, (uint8_t)NONE); }
static bool busy() { return owner.load() != NONE; }
static const char *who() { uint8_t o = owner.load(); return o < N ? NAMES[o] : ""; }
// why a call can't start now, for the pages ("" = it can)
static String why() {
  if (busy()) return String("waiting: ") + who() + " is using the internet";
  if (!memOk()) return "waiting for free memory";
  return "";
}

// ---------------------------------------------------------------- a GET over HTTPS, in a task
// For the apps that ask one small answer at a time (Weather, Traffic): get() takes the turn and
// starts the task (nullptr: not now, ask again at the next tick); the task gives the turn back
// as soon as the TLS memory is freed. done(): the answer is there (code, body); then delete it.
// drop(): nobody waits for it any more (the NAS stops): the task deletes it when it ends.
struct Job {
  uint8_t who;
  uint16_t max;                            // a bigger answer is refused (code -100)
  String url, body;
  int code = 0;                            // HTTP code, or < 0: -100 too big, -101 can't reach, -102 no memory
  std::atomic<uint8_t> st{1};              // 1 running, 2 done, 3 abandoned
};
struct Cap : public Stream {                // collects an answer into a String, up to max bytes
  String &s;
  size_t max;
  bool over = false;
  Cap(String &b, size_t m) : s(b), max(m) {}
  size_t write(uint8_t c) override { if (s.length() >= max) { over = true; return 0; } s += (char)c; return 1; }
  size_t write(const uint8_t *b, size_t n) override {
    if (s.length() + n > max) { over = true; return 0; }
    for (size_t i = 0; i < n; i++) s += (char)b[i];
    return n;
  }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  void flush() override {}
};
static void jobTask(void *p) {
  Job *j = (Job *)p;
  {
    NetworkClientSecure *sc = new (std::nothrow) NetworkClientSecure();
    HTTPClient *h = new (std::nothrow) HTTPClient();
    if (sc && h) {
      sc->useBuiltinCACertBundle();            // the server's certificate checked
      h->setConnectTimeout(6000);
      h->setTimeout(9000);
      h->setUserAgent("QuasiOS");
      if (h->begin(*sc, j->url)) {
        j->code = h->GET();
        if (j->code > 0) {
          int sz = h->getSize();
          if (sz > (int)j->max) j->code = -100;
          else {                                 // read with a cap: an answer without its length can't grow past max
            j->body.reserve(sz > 0 ? sz : 1024);
            Cap cap(j->body, j->max);
            int r = h->writeToStream(&cap);
            if (cap.over) { j->body = ""; j->code = -100; }
            else if (r < 0) { j->body = ""; j->code = -101; }
          }
        }
        h->end();
      } else j->code = -101;
    } else j->code = -102;
    delete h;
    delete sc;
  }
  give(j->who);                                // its memory is back: the next call may start
  uint8_t run = 1;
  if (!j->st.compare_exchange_strong(run, 2)) delete j;   // abandoned meanwhile
  vTaskDelete(nullptr);
}
static Job *get(uint8_t who, const String &url, uint16_t max) {
  if (!take(who)) return nullptr;
  Job *j = new (std::nothrow) Job();
  if (!j) { give(who); return nullptr; }
  j->who = who; j->max = max; j->url = url;
  if (xTaskCreate(jobTask, "net", 10240, j, 1, nullptr) != pdPASS) { delete j; give(who); return nullptr; }
  return j;
}
static bool done(Job *j) { return j && j->st.load() == 2; }
static void drop(Job *&j) {
  if (!j) return;
  uint8_t run = 1;
  if (!j->st.compare_exchange_strong(run, 3)) delete j;   // it had ended already
  j = nullptr;
}
static String errText(int code, const char *server) {   // a failed call, in words
  if (code == 429) return "too many requests: later";
  if (code == -100) return "answer too big";
  if (code < 0) return String("can't reach ") + server;
  return String(server) + " answered " + String(code);
}

}  // namespace netgate
