// On-board test of the Backup app, compiled only with -DBACKUP_SELFTEST (never in a release).
// Included at the end of proc_backup.h, inside its namespace. With the app opened from the USB
// console ("run backup"), it goes by itself:
//  1 looks at the whole card: files, bytes, speed;                    2 again: must read nothing
//  3 without the big files: makes the ZIP here (its CRC is the reference), then downloads it
//    from the board's own web server, breaking the connection several times and going on with
//    Range: the same CRC must come out, and the app must say "done" only at the end
//  4 adds two files and changes one: "only new" must have those alone; that ZIP is printed in
//    base64, for a computer to open. Its files are deleted.
#include <mbedtls/base64.h>

static int stT = 0;
static uint32_t atT = 0, refCrc = 0;
static volatile int cliSt = 0;                   // 0 working, 1 all right, 2 wrong
static volatile uint32_t cliCrc = 0, cliBreaks = 0, cliMs = 0;
static volatile uint64_t cliGot = 0;
static void writeT(const char *p, const char *s) { File f = SD.open(p, "w"); f.print(s); f.close(); }
static void clientTask(void *) {
  uint32_t t0 = millis(), crc = 0;
  uint64_t pos = 0, tot = hd.zip;
  uint8_t *b = (uint8_t *)malloc(2048);
  for (int go = 0; pos < tot && go < 12; go++) {
    NetworkClient c;
    if (!c.connect(IPAddress(127, 0, 0, 1), 80)) { Serial.println("BT client: no connection"); vTaskDelay(500); continue; }
    c.printf("GET /api/backup/get?test=1&id=%u HTTP/1.1\r\nHost: x\r\nRange: bytes=%llu-\r\n\r\n", (unsigned)hd.id, (unsigned long long)pos);
    String l, cr;
    uint32_t w = millis();
    while (millis() - w < 8000) { if (!c.available()) { vTaskDelay(1); continue; } l = c.readStringUntil('\n'); if (l.startsWith("Content-Range")) cr = l; if (l == "\r") break; }
    if (go < 2) Serial.printf("BT answer: %s\n", cr.c_str());
    uint64_t stopAt = go < 5 ? pos + tot / 7 + go * 1237 : tot;      // the first five break before the end
    w = millis();
    while (pos < stopAt && millis() - w < 10000) {
      int n = c.read(b, 2048);
      if (n > 0) { if (pos + n > stopAt) n = stopAt - pos; crc = crc32Fast(crc, b, n); pos += n; w = millis(); } else vTaskDelay(1);
    }
    c.stop();
    if (pos < tot) cliBreaks++;
    vTaskDelay(300);
  }
  free(b);
  cliCrc = crc; cliGot = pos; cliMs = millis() - t0;
  cliSt = pos == tot && crc == refCrc ? 1 : 2;
  vTaskDelete(nullptr);
}
static void say(const char *t) {
  Serial.printf("BT %s: st %d, %u files, %llu bytes in the ZIP %llu, all %u, skipped %u (%s), %u ms, note '%s', heap %u\n", t, st, (unsigned)hd.n, (unsigned long long)hd.bytes,
                (unsigned long long)hd.zip, (unsigned)hd.all, (unsigned)hd.skipped, skippedName.c_str(), (unsigned)(millis() - atT), note.c_str(), (unsigned)ESP.getFreeHeap());
}
static void selftest() {
  bool idle = st != COUNT && st != READ;
  switch (stT) {
    case 0: Serial.println("BT start"); SD.remove(IDX); onlyNew = false; withApps = true; atT = millis(); scanStart(); stT = 1; break;
    case 1: if (idle) { say("1 whole card"); atT = millis(); scanStart(); stT = 2; } break;
    case 2: if (idle) { say("2 again"); skipBig = true; mkdirs(SD, "/bktest/sub"); writeT("/bktest/a perché.txt", "one"); writeT("/bktest/sub/b.txt", "two"); atT = millis(); scanStart(); stT = 3; } break;
    case 3:
      if (!idle) break;
      say("3 no big files");
      {
        atT = millis();
        auto *z = new bkz::Stream(card);
        z->start();
        size_t n;
        uint64_t tt = 0;
        refCrc = 0;
        while ((n = z->fill(buf, BUFSZ))) { refCrc = crc32Fast(refCrc, buf, n); tt += n; delay(1); }
        Serial.printf("BT made here: %llu bytes, bad %u, changed %d, crc %08x, %u ms\n", (unsigned long long)tt, (unsigned)z->bad, z->changed, (unsigned)refCrc, (unsigned)(millis() - atT));
        delete z;
        card.end();
      }
      atT = millis();
      xTaskCreate(clientTask, "btcli", 6144, nullptr, 1, nullptr);
      stT = 4;
      break;
    case 4:
      if (!cliSt || (st == WAITEND || st == SEND)) break;
      Serial.printf("BT download: %s, %llu bytes, crc %08x, broken %u times, %u ms, state %d (6 = done), done %d\n", cliSt == 1 ? "SAME" : "WRONG", (unsigned long long)cliGot, (unsigned)cliCrc,
                    (unsigned)cliBreaks, (unsigned)cliMs, st, hd.done);
      delay(2100);                               // FAT keeps the times in steps of 2 s
      writeT("/bktest/a perché.txt", "changed!");
      writeT("/bktest/sub/new.txt", "a new file");
      writeT("/bktest/empty.txt", "");
      onlyNew = true; atT = millis(); scanStart(); stT = 5;
      break;
    case 5:
      if (!idle) break;
      say("4 only new");
      if (st == READY && hd.zip < 200000) {
        auto *z = new bkz::Stream(card);
        z->start();
        uint8_t in[48];
        char o[80];
        size_t n, ol;
        Serial.println("BT ZIP BEGIN");
        while ((n = z->fill(in, 48))) { mbedtls_base64_encode((uint8_t *)o, sizeof o, &ol, in, n); o[ol] = 0; Serial.println(o); }
        Serial.println("BT ZIP END");
        delete z;
        card.end();
      }
      {                                          // a file that changes after the look: the ZIP must stop
        writeT("/bktest/sub/new.txt", "longer than before");
        auto *z = new bkz::Stream(card);
        z->start();
        while (z->fill(buf, BUFSZ)) {}
        Serial.printf("BT changed file: %s\n", z->changed ? "the ZIP stopped, right" : "WRONG, not noticed");
        delete z;
        card.end();
      }
      rmrf(&SD, "/bktest");
      SD.remove(IDX);
      prefs.begin("backup", false); prefs.clear(); prefs.end();
      st = IDLE; full = true; skipBig = false;
      Serial.println("BT end");
      stT = 6;
      break;
  }
}
