// QuasiLink example: a board that takes commands and answers questions from
// QuasiPC's Q Automate. On QuasiPC:
//   - Apps > ESP Server > Pair and manage boards: give this board "Commands";
//   - Apps > Q Automate > Connections: turn on "Commands and questions to devices";
//   - a rule, e.g. "At 07:00 -> Send a command to a device: example, light-on",
//     or "Every 10 minutes -> Ask a device: example, temp" and another rule
//     "A device answers: example, temp, >30 -> Notify".
#include <QuasiLink.h>

QuasiLink q;
const char *PIN = "000000";   // the PIN QuasiPC shows (only the first time)
const int LED = 8;            // a pin with a LED (change it for your board)

void setup() {
  Serial.begin(115200);
  pinMode(LED, OUTPUT);
  q.begin();
  if (!q.paired() && !q.pair("example", PIN)) Serial.println("pairing failed: " + q.lastError());

  q.onCommand("light-on", [](const String &text, String &reply) { digitalWrite(LED, HIGH); reply = "on"; return true; });
  q.onCommand("light-off", [](const String &text, String &reply) { digitalWrite(LED, LOW); reply = "off"; return true; });
  q.onCommand("say", [](const String &text, String &reply) { Serial.println("QuasiPC says: " + text); return true; });
  q.onQuestion("temp", [](String &answer) { answer = String(temperatureRead(), 1); return true; });
  q.onQuestion("uptime", [](String &answer) { answer = String(millis() / 60000) + " min"; return true; });

  q.status("ready");          // the first contact also tells QuasiPC this board takes commands
  Serial.printf("commands allowed: %s\n", q.canCommand() ? "yes" : "no (give it the Commands permission)");
}

void loop() {
  q.loop();                   // answers QuasiPC as soon as it says something waits
  // A board that sleeps: call q.checkMail() right after waking, before going back to sleep.
}
