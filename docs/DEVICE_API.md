# QuasiPC as a server for other ESP32 boards

QuasiPC (while the NAS runs) can keep the **logs**, **files** and **state** of
other boards (sensors, gadgets, any maker's project), hand **shared files**
back to them and, if allowed, send them **commands and questions** from Q
Automation (below). It is first of all an **ESP-NOW server**: that is what an ESP32
does well and a Raspberry Pi or a Jetson can't do easily. HTTP is there as a
**backup**, for the moments or the boards where ESP-NOW can't be used (other
devices can serve HTTP better).

| | ESP-NOW (main) | HTTP (backup) |
|---|---|---|
| The board needs | nothing: no IP, no router | Wi-Fi: QuasiPC's hotspot or the same home network |
| Client | `extras/QuasiLink` (Arduino library), protocol in `src/nas_link_proto.h` | `extras/NasLogger` (Arduino library) |
| Security | X25519 key exchange + AES-128-GCM on every frame | a 32-character key per board (only its hash is kept) |
| Pairing | the same 6-digit PIN | the same 6-digit PIN |

Everything a board sends ends up in one folder per board, on the microSD (the
internal memory when there is no card):

```
/.sys/devices/<name>/logs/<log>-YYYY-MM-DD.log   one file per log per day (<log>.log, rotating at 1 MB, while QuasiPC has no clock)
/.sys/devices/<name>/logs/status-YYYY-MM-DD.log  every change of state
/.sys/devices/<name>/files/<file>                whole files, replaced when sent again
/Shared/...                                      files for the boards: put there by the master,
/Shared/<name>/<file>                            or published by a board
```
The master opens them from the NAS (Settings > Devices, the 📁 button next to
each board); people not logged in don't see them (the folder is hidden for
them at the first pairing).
At most 16 boards. Names (board, log, file): letters, digits, `.` `_` `-`,
max 24 characters, not starting with a dot.

## Turning it on

The ESP Server is **off** until the master turns it on: NAS page ->
**Apps -> ESP Server -> Turn on** (it sits among the apps, but it is a part
of the NAS and runs with it). While it is off every `/dev/...` request gets
`503` and ESP-NOW does not listen. Turning it off keeps the paired boards and
their files; they just can't send until it is on again. When it is on,
ESP-NOW always listens (a few KB of RAM), so a board that was removed gets a
clear `UNPAIRED` answer instead of silence.

## Permissions

The master chooses what each board may do, before pairing it (Settings >
Devices, "The next board can") and any time later (the **Send** / **Read**
buttons next to each board):

| Permission | The board may |
|---|---|
| **Send** | write logs, files and its state; publish files in `/Shared/<its name>/` |
| **Read** | read and list the `/Shared` folder (everything in it) |
| **Commands** | take commands and questions from Q Automate (off by default; also needs Q Automate > Connections > "Commands and questions to devices") |

A board can **always read its own folder** (what it sent: `files/...`,
`logs/...`), whatever its permissions. Boards paired before permissions
existed keep Send only. Nothing else on QuasiPC (users' files, settings,
accounts) is ever reachable from a board.

**Paths** used by the boards:

| Path | Means |
|---|---|
| `files/x`, `logs/x`, `` (empty) | its own folder, `/.sys/devices/<name>/...` |
| `shared`, `shared/a/b.txt` | `/Shared`, `/Shared/a/b.txt` |

Folder and file names: no `..`, no names starting with a dot, at most 6 levels.

## Pairing

1. The master presses **Pair a device** (Apps > ESP Server > Pair and manage boards,
   or Settings > Devices).
   QuasiPC shows a 6-digit PIN on the page and on its screen, valid for
   **10 minutes**. Five wrong tries close it.
2. The board sends its name and the PIN, once (HTTP or ESP-NOW, below), and
   keeps what it gets back. Pairing again with the same name replaces the old
   key.

## HTTP

Base address: `http://quasipc.local` (or the hotspot's address, usually the
board's gateway). After pairing, every request carries
`Authorization: Bearer <key>`.

| Request | Body | Answer |
|---|---|---|
| `POST /dev/pair?name=<name>&pin=<pin>` | - | `200` the key (32 hex characters); `403` wrong PIN / pairing closed |
| `POST /dev/log[?f=<log>][&stamp=1]` | text, up to 64 KB | appended to the log of the day (`f`, default `log`); `stamp=1` puts the time at the start of each line |
| `POST /dev/put?f=<file>` | the whole file, up to 1 MB | the file, replaced only once it arrived complete |
| `POST /dev/status?s=<state>[&t=<text>]` | - | the board's state (below) |
| `POST /dev/stats?t=<figures>` | - | its CPU, RAM, disks... for QuasiPC's screen (Remote Stats, below) |
| `POST /dev/put?f=<file>&shared=1` | the whole file, up to 1 MB | published as `/Shared/<name>/<file>` (Send) |
| `GET /dev/list?d=<path>` | - | `{"d":"...","files":[{"n":"name","s":size,"dir":false}]}` (max 256 entries) |
| `GET /dev/get?f=<path>[&off=N][&len=N]` | - | the file, or `len` bytes from `off`; header `X-File-Size` = the whole size |
| `GET /dev/ping` | - | `{"name":"...","time":<unix time, 0 if QuasiPC has no clock>}` |
| `GET /dev/poll` | - | `204` nothing waits; `200` `{"id":N,"kind":"cmd"\|"ask","name":"...","text":"...","more":N}` (Commands) |
| `POST /dev/answer?id=<id>&r=<0\|1\|2>&t=<text>` | - | the answer to that command or question: `r` 0 done / 1 failed / 2 unknown name, `t` up to 160 characters (Commands) |

Answers: `200` done, `401` key not valid (pair again), `400` bad name or path,
`403` not allowed (the permission is missing), `404` not found, `413` too big,
`503` the ESP Server is off, `507` storage full or missing.

**Important**: `/dev/log` and `/dev/put` have a body; for those requests the
web server does not read the arguments of the URL. Send them **also** in an
`X-Args` header, with the same text: `X-Args: f=today.csv&stamp=1`.
NasLogger (1.1 and later) does it.

```cpp
#include <NasLogger.h>
NasLogger nas;
void setup() {
  WiFi.begin("QuasiPC-XXXX", "password");
  nas.begin();                                   // quasipc.local
  if (!nas.paired()) nas.pair("garden", "123456");   // the PIN from the NAS page, once
}
void loop() {
  nas.log("temp=21.5");                          // buffered, sent every 30 s
  nas.loop();
  nas.put("today.csv", csv);                     // a whole file
  nas.status("watering", "zone 2");              // its state
  nas.putShared("weather.json", json);           // for the other boards (Send)
  String w; nas.get("shared/station/weather.json", w);   // another board's file (Read)
  String cfg; nas.get("files/config.json", cfg);  // its own file (always)
  String ls; nas.list("shared", ls);             // JSON
}
```

## ESP-NOW

Frames of at most 250 bytes, one at a time, each acknowledged. For Arduino
boards use **QuasiLink** (below). For a client in another language
(ESP-IDF, MicroPython...) the byte-by-byte format is at the end of this
document; in C/C++ copy `src/nas_link_proto.h` into the project unchanged
(QuasiLink keeps an identical copy).

Every frame: `'N' 'L' version type | kid[4] | seq (u32 LE)`, 12 bytes.

| Frame | Direction | Content |
|---|---|---|
| `PAIR_REQ` | board -> broadcast | its X25519 public key, its Wi-Fi channel, its name, a proof made with the PIN |
| `PAIR_OK` / `PAIR_NO` | QuasiPC -> board | QuasiPC's public key, channel, name, proof / why not |
| `HELLO` / `HELLO_OK` | both | opens a session: QuasiPC's time, channel, whether it has storage |
| `NOSESS` | QuasiPC -> board | "say HELLO again" (QuasiPC restarted) |
| `UNPAIRED` | QuasiPC -> board | "this board is not paired here any more" (removed, or paired again over HTTP): pair again |
| `PING` | QuasiPC -> board | "are you on?": ignore it (below) |
| `LOG` | board -> QuasiPC | log name + text, appended to the log of the day |
| `FBEGIN` / `FDATA` / `FEND` | board -> QuasiPC | a whole file: name + size, pieces with their offset, CRC-32 at the end |
| `STATUS` | board -> QuasiPC | state length + state + text (below) |
| `STATS` | board -> QuasiPC | its figures for Remote Stats (below) |
| `LIST` | board -> QuasiPC | path + the first entry wanted |
| `GET` | board -> QuasiPC | path + offset: one piece of a file (217 bytes) |
| `ACK` | QuasiPC -> board | status + a value (e.g. the offset to go on from) |
| `REPLY` | QuasiPC -> board | status + a value + data: the answer to `LIST` / `GET` |

`HELLO_OK` tells the board its permissions (flags `SEND`, `READ`). A refused
request gets the status `DENIED`, a missing file `NOTFOUND`. `FBEGIN` with the
name `shared/<file>` publishes the file in `/Shared/<board>/`.

With **QuasiLink** none of this has to be written by hand:

```cpp
#include <QuasiLink.h>
QuasiLink q;
void setup() {
  q.begin();                                     // no Wi-Fi network needed
  if (!q.paired()) q.pair("garden", "123456");   // the PIN from QuasiPC, once
}
void loop() {
  q.log("temp=21.5\n");
  q.put("today.csv", csv);
  q.putShared("weather.json", json);
  q.status("watering", "zone 2");
  String w; q.get("shared/station/weather.json", w);
  q.list("shared", [](const char *name, uint32_t size, bool dir) { /* ... */ });
}
```
A board that is not on any Wi-Fi network looks for QuasiPC on every channel
by itself. Speed: about 200 bytes per round trip, fine for logs, settings and
small files (tens of KB); for big files HTTP is faster.

After pairing everything is AES-128-GCM with the key from the X25519
exchange (it never travels over the air). The board repeats a frame until its
`ACK` arrives; QuasiPC answers a repeated frame with the same `ACK`, so
nothing is written twice. `seq` only grows inside a session: old frames can't
be replayed.

**Channel**: ESP-NOW works only when both boards are on the same Wi-Fi
channel.
- Board connected to a Wi-Fi network: it tells QuasiPC its channel. With
  QuasiPC on the same home Wi-Fi, both follow the router; with QuasiPC on its
  own hotspot, the hotspot moves to the board's channel (and stays there after
  a restart). QuasiPC on a different network refuses the pairing (code 5).
- Board not connected to any network: it says "channel 0" and looks for
  QuasiPC on channels 1-13 by itself (QuasiLink does it).

## Commands and questions (Q Automate)

A rule of Q Automate can **send a command** to a board ("light-on", with an
optional text) or **ask it a question** ("temp"); the answer goes into the
history and can start other rules ("A device answers a question: garden, temp, >30").
Off by default, twice: the board needs the **Commands** permission, and Q
Automation needs "Commands and questions to devices" (Connections). With
either off nothing is kept in memory.

QuasiPC never pushes a command: it keeps it until the board **fetches** it
(or until it expires, chosen by the rule; an expired one is written in the
history as "no answer"). So a board that sleeps finds its commands when it
wakes.

- **ESP-NOW**: the board says in `HELLO` that it takes commands (`caps`,
  below). Then QuasiPC tells it when something waits: a `MAIL` frame (every
  20 s, at most 6 times) and the bit `0x80` in the status of every answer.
  The board sends `POLL`, does it, and sends `ANSWER`.
- **HTTP**: the board asks `GET /dev/poll` from time to time (NasLogger: every
  30 s) and answers with `POST /dev/answer`.

Names: 1-24 of `a-z 0-9 - _`. A name the board doesn't know: answer "unknown"
(the libraries do it).

```cpp
q.onCommand("light-on", [](const String &text, String &reply) { digitalWrite(4, 1); reply = "on"; return true; });
q.onQuestion("temp", [](String &answer) { answer = String(readTemp(), 1); return true; });
void loop() { q.loop(); }   // a board that sleeps: q.checkMail() after waking
```
(QuasiLink; NasLogger has the same `onCommand` / `onQuestion`, its `loop()`
polls.) Full example: `extras/QuasiLink/examples/commands`.

**DogC** takes them too (its dashboard: NAS Backup › Commands from QuasiPC, off
by default; it asks every 5 minutes, at once when it talks to QuasiPC anyway).
Commands: `backup`, `check-links`, `check-ports`, `check-bitcoin`, `note`
(writes the text in its activity log). Questions: `status`, `alerts`,
`devices`, `bluetooth`, `router` (ms), `memory` (KB free), `uptime` (minutes).

## The state of a board (`/dev/status`, `STATUS`)

One word, lowercase letters, digits and `-` (max 16), plus an optional text
(max 100). QuasiPC keeps the last one in memory and writes every change in
`logs/status-<day>.log`.

**QuasiPets** shows one paired board on its first pet (chosen in the
QuasiPets page), with **two states only**: **online** or **unreachable**.
QuasiPC finds out by itself:

1. Anything the board sends (ESP-NOW or HTTP) means online.
2. After a minute of silence: an ESP-NOW `PING` to the board's MAC address,
   4 tries 8 s apart (each try = 3 frames 150 ms apart, for boards whose
   Wi-Fi saves power). The board's Wi-Fi chip acknowledges the frame by
   itself, even with ESP-NOW off, so the board needs no code for it.
3. All failed: 30 s later an HTTP check (a connection to port 80 at its last
   IP or `<name>.local`), and another one 30 s later. Works only when both
   are on the same network: it is the backup.
4. All failed: unreachable. A new round every minute.

Not yet verified on real hardware: that the chip acknowledges with ESP-NOW
off (expected).

While online, the state the board sends picks the animation:

| State | On the board's screen |
|---|---|
| `guarding` | DogC on watch, radar waves |
| `sniffing` | nose to the ground, the ground runs by |
| `checking` / `hunting` | a retro scene: DogC jumps out of the bushes |
| `alert` | like guarding, with a flashing red frame |
| anything else | on watch |
| (unreachable) | lying still, a grey `?` |

## Remote Stats (`/dev/stats`, `STATS`)

QuasiPC's screen normally turns through its own CPU, RAM and storage. With
**Apps > Remote Stats** (off until the master turns it on) it shows another
device's instead, while that device sends them: a computer
(`extras/QuasiStats/quasi_stats.py`, also downloadable from the Remote Stats
page), a board (`q.stats()`, `nas.stats()`), DogC, or a phone with the page
open (the battery, where the browser gives it).

The figures are one line of `name=value`, separated by spaces, values in
percent (0-100, decimals rounded):

    cpu=12 ram=40 gpu=5 bat=80 disk.C=61 disk.SSD=30 every=5

- `cpu`, `ram`, `gpu`, `bat`: each optional; shown in this order.
- `disk.<name>`: up to 4, the name 1-3 letters or digits (C, D, SSD, SD, SYS),
  shown as written.
- `every`: seconds to the next send (default 5). QuasiPC treats the device as
  gone after 2.5 times that (plus 4 s) and shows its own figures again, until
  the next send.

They are kept in RAM only (never written on the card), so they can come every
few seconds. On the screen another device's page is drawn upside down: the bar
on top, `CPU 42%` at the bottom.

## Limits

- Only while the NAS runs. An app that stops the NAS stops the server too,
  and so does Blue Radar (or any Bluetooth app), which runs on QuasiOS-BT:
  boards keep their data and retry.
- At most 16 paired boards; a folder listing gives at most 256 entries.
- One file at a time over ESP-NOW (from any board); a log up to 64 KB per
  HTTP request; files up to 1 MB.
- `/Shared` follows the NAS's own permissions for people: put there only what
  the boards should read, and use NAS > + > Permissions on it if people not
  logged in should not see it.
- Tested on QuasiPC itself (build, start); the libraries are built for
  ESP32 and ESP32-C6 but the two-board exchange still has to be tried on real
  hardware.

## Libraries

| | For | API reference |
|---|---|---|
| NasLogger | HTTP (the board is on QuasiPC's hotspot or the same network) | `extras/NasLogger/README.md` |
| QuasiLink | ESP-NOW (no network needed) | `extras/QuasiLink/README.md` |

Both are plain header-only Arduino libraries for ESP32 boards (any model):
copy the folder into the project's `lib/` (PlatformIO) or the Arduino
`libraries/` folder. Each has an example in `examples/basic`.

## ESP-NOW wire format

For writing a client without QuasiLink. All numbers are little endian. `|`
joins fields; `[n]` is n bytes.

### Header (12 bytes, every frame)

`'N' 'L' | version = 1 | type | kid[4] | seq u32`

- `kid`: the key id (below); zeros while pairing.
- `seq`: pairing = a random number; `HELLO` = anything; data frames = 1, 2, 3...
  growing inside a session (start again from 1 after each `HELLO`).

### Pairing (not encrypted)

| Type | Frame | Body |
|---|---|---|
| `0x01` | `PAIR_REQ` board -> broadcast `FF:FF:FF:FF:FF:FF` | `pubD[32] \| homeCh u8 \| nameLen u8 \| name \| proof[16]` |
| `0x02` | `PAIR_OK` QuasiPC -> board (same `seq`) | `pubN[32] \| nasCh u8 \| nameLen u8 \| nasName \| proof[16]` |
| `0x03` | `PAIR_NO` QuasiPC -> board (same `seq`) | `code u8`: 1 pairing closed, 2 wrong PIN, 3 too many boards, 4 bad name, 5 not on QuasiPC's channel |

- `pubD`, `pubN`: X25519 public keys (32 bytes, RFC 7748).
- `homeCh`: the board's Wi-Fi channel if it is connected to a network, else 0.
  On its hotspot QuasiPC moves to `homeCh`; on a home network it refuses a
  different channel (code 5).
- `name`: 1-24 characters, letters, digits, `.` `_` `-`.
- Board proof = first 16 bytes of `HMAC-SHA256(key = the 6 PIN digits as text,
  "NLpair1" | pubD | homeCh | name)`.
- QuasiPC proof = first 16 bytes of `HMAC-SHA256(PIN, "NLok1" | pubN | pubD | nasName)`:
  the board checks it before trusting the answer.
- Secret `Z` = X25519(own private key, other public key), 32 bytes.
- `key` = first 16 bytes of `SHA256("NLkey1" | Z | pubD | pubN)`.
- `kid` = first 4 bytes of `SHA256("NLkid1" | key)`.
- The board keeps `key`, `kid`, QuasiPC's MAC (the sender of `PAIR_OK`) and
  `nasCh`. Repeat `PAIR_REQ` (same bytes) every ~200 ms until an answer; a
  board without a network tries channels 1-13.

### Session

AES-128-GCM with `key`, 16-byte tag at the end of the frame. IV (12 bytes) =
`base[7] | direction u8 | seq u32` (direction 0 = board -> QuasiPC, 1 = back).

| Type | Frame | Layout |
|---|---|---|
| `0x10` | `HELLO` board -> QuasiPC | header \| `nonceD[7]` \| enc(`time u32 \| homeCh u8 [\| caps u8]`) \| tag. base = `nonceD`, AAD = header + nonceD (19 bytes). `time` = unix time, 0 if unknown |
| `0x11` | `HELLO_OK` QuasiPC -> board, seq 0 | header \| `nonceD[7]` (the same) \| enc(`sess[7] \| time u32 \| nasCh u8 \| flags u8`) \| tag. base = `nonceD`, AAD 19 bytes |
| `0x12` | `NOSESS` QuasiPC -> board | header only, not encrypted: say `HELLO` again |
| `0x13` | `UNPAIRED` QuasiPC -> board | header only (the frame's kid and seq), not encrypted: the kid is not paired here any more. Show "pair again"; don't delete the key because of it (anyone could fake it) |
| `0x15` | `MAIL` QuasiPC -> board, seq 0 | header only (the board's kid), not encrypted: a command or question waits, send `POLL`. Accept it only from QuasiPC's MAC; a fake one only makes the board ask |
| `0x14` | `PING` QuasiPC -> board, seq 0 | header only, not encrypted: ignore it. The Wi-Fi chip's own acknowledgement is the answer |

`flags`: 1 = QuasiPC has storage, 2 = Send allowed, 4 = Read allowed,
8 = Commands allowed.

`caps` (optional; older boards leave it out, an older QuasiPC ignores it):
1 = the board takes commands and questions. Only such boards get `MAIL` and
the status bit `0x80`.

Data frames: header \| enc(body) \| tag, base = `sess`, AAD = the 12-byte
header. The answer has the same `seq`.

| Type | Frame | Body |
|---|---|---|
| `0x20` | `LOG` | `nameLen u8 \| logName \| text` (text up to 221 - nameLen bytes; send long text in several frames) |
| `0x21` | `FBEGIN` | `nameLen u8 \| name \| size u32` (name = `file` or `shared/file`; size up to 1 MB) |
| `0x22` | `FDATA` | `offset u32 \| data` (up to 218 bytes) |
| `0x23` | `FEND` | `crc32 u32` of the whole file (CRC-32 IEEE, the same as `zlib.crc32`) |
| `0x24` | `STATUS` | `stateLen u8 \| state \| text` (state 1-16 of `a-z 0-9 -`, text up to 100) |
| `0x25` | `LIST` | `pathLen u8 \| path \| start u16` |
| `0x26` | `GET` | `pathLen u8 \| path \| offset u32` |
| `0x27` | `POLL` | nothing. Answer `REPLY`: status 0 with `value` = how many more wait after this one, `data` = `kind u8 (1 command, 2 question) \| id u16 \| nameLen u8 \| name \| text`; status 9 nothing waits; status 8 no Commands permission |
| `0x28` | `ANSWER` | `id u16 \| result u8 (0 done, 1 failed, 2 unknown name) \| text` (to a question: the answer). Answer `ACK` |
| `0x29` | `STATS` | the figures as text, up to 200 bytes (Remote Stats, below). Answer `ACK`; needs Send but no storage |
| `0x30` | `ACK` (answer) | `status u8 \| value u32` |
| `0x31` | `REPLY` (answer to `LIST`/`GET`) | `status u8 \| value u32 \| data` (up to 217 bytes) |

- `FDATA` answer: `value` = bytes received so far. Status 4 (out of step):
  go on from `value`.
- `LIST` answer: `value` = entries in the folder; `data` = entries from
  `start`, each `flags u8 (1 = folder) | size u32 | nameLen u8 | name`. Ask
  again with `start` + the entries received until all have arrived.
- `GET` answer: `value` = the file's size; `data` = the bytes from `offset`.
  Ask again with the next offset until `offset` = size.

Status: 0 OK, 1 busy (another board is sending a file: retry in a while),
2 storage full or missing, 3 bad name or path, 4 out of step, 5 file damaged
(CRC), 6 too big, 7 no file being sent, 8 not allowed (permission), 9 not found.
Bit `0x80` added to any status (boards with `caps` 1 only): a command or
question waits, send `POLL`. Mask it off before reading the status.

### Rules

- One frame at a time. Repeat the **same bytes** every ~200 ms until the
  answer with the same `seq` arrives; QuasiPC answers a repeated frame with
  the same cached answer and does not apply it twice.
- `NOSESS`, or no answer for a while: send `HELLO`, then go on with `seq` = 1.
- `UNPAIRED` (to `HELLO` or a data frame), **from QuasiPC's own MAC address**: stop and ask the user to pair again. A broadcast `HELLO` gets `UNPAIRED` from every other QuasiPC in range too: ignore those.
- A file not continued for 30 s is dropped; QuasiPC takes one file at a time
  from all boards (status 1 for the others for up to 15 s).
- Paths: `files/x`, `logs/x` (own folder), `shared/...` (needs Read), at
  most 64 bytes.
