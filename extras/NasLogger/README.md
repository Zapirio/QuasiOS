# NasLogger

Arduino library for ESP32 boards: send logs, files and state to **QuasiPC's
ESP Server** over HTTP, and read files back. The board must be on
QuasiPC's hotspot or on the same network. Full protocol: `docs/DEVICE_API.md`.

On QuasiPC: NAS page -> Apps -> **ESP Server** -> Turn on -> Pair and
manage boards -> choose the permissions -> **Pair a device** (a PIN, valid 10
minutes).

```cpp
#include <NasLogger.h>
NasLogger nas;
void setup() {
  WiFi.begin("QuasiPC-XXXX", "password");
  while (WiFi.status() != WL_CONNECTED) delay(200);
  nas.begin();
  if (!nas.paired()) nas.pair("garden", "123456");
}
void loop() { nas.log("temp=21.5"); nas.loop(); delay(1000); }
```

| Function | What it does | Needs |
|---|---|---|
| `begin(host = "quasipc.local", bufferBytes = 4096, sendEveryMs = 30000)` | loads the key kept in NVS | - |
| `pair(name, pin)` | pairs once; the key is kept in NVS (namespace `naslog`) | the PIN |
| `paired()`, `unpair()` | | |
| `log(line)`, `printf(fmt, ...)` | adds a line to the RAM buffer (QuasiPC adds the time) | Send |
| `loop()` | sends the buffer every `sendEveryMs`, retries on failure | Send |
| `flush(logName = "log")` | sends the buffer now | Send |
| `put(file, data, len)` / `put(file, text)` | a whole file (up to 1 MB) in its `files/` folder | Send |
| `putShared(file, data, len)` / `putShared(file, text)` | publishes `/Shared/<name>/<file>` for the other boards | Send |
| `status(state, text = "")` | its state: 1-16 of `a-z 0-9 -`, text up to 100 | Send |
| `stats(text)` | its figures for QuasiPC's screen (Remote Stats), in percent: `"cpu=12 ram=40 gpu=5 bat=80 disk.SD=61 every=5"` (up to 4 `disk.<1-3 letters>`; `every` = seconds to the next send). RAM only on QuasiPC, never written | Send |
| `get(path, String &out, maxLen = 16384)` | reads a small file into RAM | own folder: always; `shared/...`: Read |
| `get(path, Stream &out)` | reads a file of any size into a Stream (e.g. an SD file) | same |
| `list(folder, String &json)` | `{"d":..,"files":[{"n":"name","s":size,"dir":false}]}` | same |
| `syncTime()` | sets this board's clock from QuasiPC's | - |
| `lastError()` | the reason of the last `false` | - |

Paths: `files/x`, `logs/x` (its own folder), `shared/...` (QuasiPC's `/Shared`).

## Commands and questions from Q Automate

Off by default on QuasiPC: give the board the **Commands** permission (ESP
Server) and turn on Q Automate > Connections > "Commands and questions to
devices".

```cpp
nas.onCommand("light-on", [](const String &text, String &reply) { digitalWrite(4, HIGH); reply = "on"; return true; });
nas.onQuestion("temp", [](String &answer) { answer = String(readTemp(), 1); return true; });
```
Return `false` for "failed"; a name without a handler is answered "unknown".
`nas.loop()` asks QuasiPC (`GET /dev/poll`) every 30 s once a handler is
set (`nas.mailEvery(ms)` to change it), or call `nas.checkMail()` yourself.
