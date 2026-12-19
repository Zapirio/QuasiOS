# The pages of the apps that work only with the microSD (Music, Gallery, Phone to SD, Vault): not in
# QuasiOS's flash but on the card, at the end of quasios-bt.bin (src/sdpages.h serves them).
# That file already reaches the card by every road of an update (GitHub, the zip, Blue Radar's
# "Install", tools/sd_send.py) and QuasiOS checks it: the pages travel with it for free.
# When Blue Radar opens, the loader copies the whole file to the program slot: the chip runs only the
# image (its own length), the pages after it lie there unused.
#
# At the end of the file:  the pages (gzip, one after the other), the index (per page: id, 16
# bytes, zero-padded; offset and length from the start of the pack, uint32 LE), where the index
# starts (uint32, from the start of the pack), then a footer of 20 bytes: "QPAGES1\0", how many
# pages, the length of the whole pack (footer included), the CRC-32 of what comes before the footer. QuasiOS knows the CRC of its own pages (BT_PAGES_CRC,
# bt_hash.cpp): a pack of another version is not used.
#
# Used by tools/btcopy.py (after the bt build) and tools/btruntime.py (before QuasiOS's build): both
# write sd-card/.sys/runtime/quasios-bt.bin = the bt build's firmware.bin + the pack.
import gzip, hashlib, os, re, struct, zlib

PAGES = [("music", "music_html.h", "MUSIC_PAGE"), ("gallery", "gallery_html.h", "GALLERY_PAGE"),
         ("transfer", "transfer_html.h", "PAGE"), ("vault", "vault_html.h", "PAGE")]
MAGIC = b"QPAGES1\0"
RX = re.compile(rb'static const char (\w+)\[\] PROGMEM = R"(\w*)\((.*?)\)\2";', re.S)


def is_sd(fn, name):                      # for tools/gzpages.py: this page is not put in the flash
    return any(f == fn and n == name for _, f, n in PAGES)


def _gz(data):
    try:
        import zopfli.gzip as zg
        return zg.compress(data)
    except ImportError:
        return gzip.compress(data, 9, mtime=0)


def pages(root):                          # [(id, gzip bytes)], packed again only when a page changes
    cache = os.path.join(root, ".pio", "sdpages")
    os.makedirs(cache, exist_ok=True)
    out = []
    for pid, fn, name in PAGES:
        src = open(os.path.join(root, "src", fn), "rb").read()
        m = [m for m in RX.finditer(src) if m.group(1).decode() == name]
        if not m:
            raise SystemExit("sdpages: %s not found in src/%s" % (name, fn))
        data = m[0].group(3)
        h = hashlib.sha1(data).hexdigest()
        gp, hp = os.path.join(cache, pid + ".gz"), os.path.join(cache, pid + ".sha1")
        if not (os.path.exists(gp) and os.path.exists(hp) and open(hp).read() == h):
            open(gp, "wb").write(_gz(data))
            open(hp, "w").write(h)
        out.append((pid, open(gp, "rb").read()))
    return out


def pack(root):
    body, index = b"", b""
    ps = pages(root)
    for pid, gz in ps:
        index += pid.encode().ljust(16, b"\0")[:16] + struct.pack("<II", len(body), len(gz))
        body += gz
    data = body + index
    index_at = len(body)
    data += struct.pack("<I", index_at)      # where the index starts (from the start of the pack)
    total = len(data) + 20
    return data + MAGIC + struct.pack("<III", len(ps), total, zlib.crc32(data) & 0xFFFFFFFF)


def strip(b):                             # the program alone (a pack already at the end goes away)
    if len(b) > 20 and b[-20:-12] == MAGIC:
        total = struct.unpack_from("<I", b, len(b) - 8)[0]
        if 20 <= total <= len(b):
            return b[:-total]
    return b


def attach(root, image_path, out=None):
    """Writes the board's quasios-bt.bin (the image + the pack; default sd-card/.sys/runtime/,
    QuasiPC's: tools/boards.py card_bin); returns (path, crc, pack length)."""
    p = pack(root)
    out = out or os.path.join(root, "sd-card", ".sys", "runtime", "quasios-bt.bin")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    data = strip(open(image_path, "rb").read()) + p
    if not os.path.exists(out) or open(out, "rb").read() != data:
        open(out, "wb").write(data)
    return out, struct.unpack_from("<I", p, len(p) - 4)[0], len(p)
