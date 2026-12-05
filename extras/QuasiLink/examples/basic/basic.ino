// QuasiLink example: pair once with QuasiPC, then send a reading every 30 s and
// read a shared file. On QuasiPC: Apps > ESP Server > Turn on > Pair and
// manage boards: choose what the board may do, press "Pair a device" and
// type the PIN below (only the first time).
#include <QuasiLink.h>

QuasiLink q;
const char *PIN = "000000";   // the PIN QuasiPC shows

void setup() {
  Serial.begin(115200);
  q.begin();
  if (!q.paired()) {
    Serial.println("pairing...");
    if (!q.pair("example", PIN)) Serial.println("pairing failed: " + q.lastError());
  }
  Serial.printf("send: %s, read: %s\n", q.canSend() ? "yes" : "no", q.canRead() ? "yes" : "no");
}

void loop() {
  static uint32_t last = 0;
  if (millis() - last < 30000) return;
  last = millis();
  float t = temperatureRead();                              // the chip's own sensor, as an example
  if (!q.log(String("temp=") + t + "\n")) Serial.println("log: " + q.lastError());
  q.status("running", (String(t, 1) + " C").c_str());
  q.putShared("temp.txt", String(t, 1));                   // other boards can read shared/example/temp.txt
  q.list("shared", [](const char *n, uint32_t s, bool dir) { Serial.printf("  shared/%s%s %u\n", n, dir ? "/" : "", (unsigned)s); });
  String cfg;
  if (q.get("files/config.txt", cfg)) Serial.println("config: " + cfg);
}
