# QuasiLink

Arduino library for ESP32 boards: talk to **QuasiPC's ESP Server** over
**ESP-NOW**: no router, no IP address, encrypted (X25519 + AES-128-GCM).
Send logs, files and state, read files back. Full protocol, also for writing
a client in another language: `docs/DEVICE_API.md`.

On QuasiPC: NAS page -> Apps -> **ESP Server** -> Turn on -> Pair and
manage boards -> choose the permissions -> **Pair a device** (a PIN, valid 10
minutes).

```cpp
#include <QuasiLink.h>
QuasiLink q;
void setup() {
  q.begin();
  if (!q.paired()) q.pair("garden", "123456");
}
void loop() { q.log("temp=21.5\n"); delay(30000); }
```

| Function | What it does | Needs |
|---|---|---|
| `begin()` | starts ESP-NOW (Wi-Fi in station mode), loads the key kept in NVS | - |
| `pair(name, pin, timeoutMs = 20000)` | pairs once; key, QuasiPC's address and channel kept in NVS (namespace `qlink`) | the PIN |
| `paired()`, `unpair()`, `name()` | | |
| `canSend()`, `canRead()` | the permissions QuasiPC's owner gave this board | - |
| `log(text, logName = "log")` | appended to today's log (`logs/<logName>-YYYY-MM-DD.log`) | Send |
| `put(file, data, len)` / `put(file, text)` | a whole file (up to 1 MB) in its `files/` folder | Send |
| `putShared(file, data, len)` / `putShared(file, text)` | publishes `/Shared/<name>/<file>` | Send |
| `status(state, text = "")` | its state: 1-16 of `a-z 0-9 -`, text up to 100 | Send |
| `stats(text)` | its figures for QuasiPC's screen (Remote Stats), in percent: `"cpu=12 ram=40 gpu=5 bat=80 disk.SD=61 every=5"` (up to 4 `disk.<1-3 letters>`; `every` = seconds to the next send). RAM only on QuasiPC, never written | Send |
| `get(path, String &out, maxLen = 16384)` | reads a small file into RAM | own folder: always; `shared/...`: Read |
| `get(path, Stream &out)` | reads a file of any size into a Stream | same |
| `list(folder, fn(name, size, isDir))` | calls `fn` for each entry of a folder | same |
| `channel()` | the Wi-Fi channel QuasiPC is on | - |
| `lastError()` | the reason of the last `false` | - |
| `removedByNas()` | true when QuasiPC answered that this board is not paired there any more (removed, or paired again over HTTP): show "pair again". The key is not deleted by itself (that answer is not encrypted); call `unpair()` when the user agrees | - |

Every call waits for QuasiPC's answer and returns `false` on failure.

**Wi-Fi channel**: if this board is connected to a Wi-Fi network, QuasiPC
must be on the same channel: on the same network, or on its own hotspot (the
hotspot moves to this board's channel). A board not connected to any network
finds QuasiPC on any channel by itself.

**Speed**: about 200 bytes per round trip: fine for logs, settings, small
files (tens of KB). For big files use HTTP (NasLogger).

`src/nas_link_proto.h` must stay identical to QuasiPC's copy.

## Commands and questions from Q Automate

Off by default on QuasiPC: give the board the **Commands** permission (ESP
Server) and turn on Q Automate > Connections > "Commands and questions to
devices".

```cpp
q.onCommand("light-on", [](const String &text, String &reply) { digitalWrite(4, HIGH); reply = "on"; return true; });
q.onQuestion("temp", [](String &answer) { answer = String(readTemp(), 1); return true; });
```
Return `false` for "failed"; a name without a handler is answered "unknown".
`q.loop()` answers as soon as QuasiPC says something waits (a `MAIL` frame
or a bit in any answer). A board that sleeps: `q.checkMail()` right after
waking. `q.canCommand()` = the permission is on. Example: `examples/commands`.
