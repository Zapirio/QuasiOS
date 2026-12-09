// The pages of the apps that work only with the microSD (Music, Gallery, Phone to SD, Vault): not in
// the flash (~31 KB) but on the card, at the end of quasios-bt.bin, the file of Blue Radar that every
// update already puts there (tools/sdpages.py makes the pack, its format is described there).
// A page is sent straight from the card, gzip as it is. The pack must be the one made with this
// QuasiOS (its CRC is BT_PAGES_CRC, bt_hash.cpp): with another one, or none, the page says how
// to put the right one there.
// Included by main.cpp after runtime.h (QuasiOS only).
#pragma once

extern const uint32_t BT_PAGES_CRC;   // bt_hash.cpp, tools/btruntime.py

namespace sdp {

static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

// where the page is in the file; "" = found, otherwise why not
static String find(File &f, const char *id, uint32_t &off, uint32_t &len) {
  uint32_t size = f.size();
  uint8_t t[24];
  if (size < 64 || !f.seek(size - 20) || f.read(t, 20) != 20 || memcmp(t, "QPAGES1", 8)) return "not there";
  uint32_t n = rd32(t + 8), total = rd32(t + 12), crc = rd32(t + 16);
  if (crc != BT_PAGES_CRC) return "from another version";
  if (total < 24 || total > size || n > 32) return "damaged";
  uint32_t start = size - total;
  if (!f.seek(size - 24) || f.read(t, 4) != 4) return "damaged";
  uint32_t idx = start + rd32(t);
  for (uint32_t i = 0; i < n; i++) {
    if (!f.seek(idx + 24 * i) || f.read(t, 24) != 24) return "damaged";
    if (strncmp((const char *)t, id, 16)) continue;
    off = start + rd32(t + 16);
    len = rd32(t + 20);
    return off + len <= size - 24 ? "" : "damaged";
  }
  return "not there";
}

static void send(const char *id) {
  trackClient();
  String why;
  if (!sdOk) why = "This app lives on the microSD: put the card in the board.";
  else {
    File f = SD.open(rt::BTF, "r");
    uint32_t off = 0, len = 0;
    String e = f ? find(f, id, off, len) : String("not there");
    if (!e.length() && f.seek(off)) {
      server.sendHeader("Content-Encoding", "gzip");
      server.setContentLength(len);
      server.send(200, "text/html", "");
      static uint8_t buf[1024];
      for (uint32_t done = 0; done < len && server.client().connected();) {
        int k = f.read(buf, min((uint32_t)sizeof buf, len - done));
        if (k <= 0) break;
        server.sendContent((const char *)buf, k);
        done += k;
      }
      f.close();
      return;
    }
    if (f) f.close();
    why = "Its page is on the microSD, inside quasios-bt.bin (the file of Blue Radar), and it is " + (e.length() ? e : String("not readable")) +
          ". On a Wi-Fi with internet the board downloads the right one by itself (in a few minutes, then reload this page); "
          "or: Apps &gt; Blue Radar &gt; Install, or copy sd-card/.sys/runtime/ of the release to the card.";
  }
  bool nas = osProc && !strcmp(osProc->id, "nas");   // inside the NAS (Music, Gallery) or an app of its own
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "text/html", String("<!doctype html><html lang=\"en\"><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
              "<title>QuasiOS</title><link rel=\"stylesheet\" href=\"/os/app.css?1\"></head><body><div class=\"wrap\"><div class=\"card\"><h2>This page is not here</h2><p>") +
              why + "</p><div class=\"btns\">" +
              (nas ? "<a class=\"btn pri\" href=\"/\" style=\"text-decoration:none\">Back to the NAS</a>"
                   : "<button class=\"btn pri\" onclick=\"fetch('/os/exit',{method:'POST'}).then(()=>setTimeout(()=>location.href='/',4000))\">Close the app</button>") +
              "</div></div></div></body></html>");
}

}  // namespace sdp
