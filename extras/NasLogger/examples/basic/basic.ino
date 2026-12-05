// NasLogger example: pairs with the QuasiOS NAS once, then logs a reading every
// 10 seconds and saves a small status file every minute.
// 1. On the NAS page: Settings > Devices > Pair a device -> PIN
// 2. Put the PIN below, flash this board, watch the serial monitor
// 3. The logs appear on the NAS in /devices/demo-board/logs/
#include <WiFi.h>
#include <NasLogger.h>

const char *WIFI_SSID = "QuasiPC-XXXX";    // the board hotspot (or your home Wi-Fi, if the NAS is on it too)
const char *WIFI_PASS = "nas12345";
const char *PIN = "000000";                // from the NAS page, needed only the first time

NasLogger nas;

void setup() {
  Serial.begin(115200);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) delay(200);
  nas.begin();
  if (!nas.paired()) {
    if (nas.pair("demo-board", PIN)) Serial.println("paired with the NAS");
    else Serial.println("pairing failed: " + nas.lastError());
  }
  nas.syncTime();
  nas.log("demo-board started");
}

void loop() {
  static uint32_t lastRead = 0, lastFile = 0;
  if (millis() - lastRead > 10000) {
    lastRead = millis();
    nas.printf("uptime=%lus heap=%u rssi=%d", millis() / 1000, ESP.getFreeHeap(), WiFi.RSSI());
  }
  if (millis() - lastFile > 60000) {
    lastFile = millis();
    nas.put("status.json", "{\"uptime\":" + String(millis() / 1000) + "}");
  }
  nas.loop();   // sends the buffered lines every 30 s, retries if the NAS is busy
  delay(10);
}
