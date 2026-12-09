# PlatformIO pre-build script: compresses the web pages of QuasiOS.
#
# Every page lives in the sources as a readable C++ raw string, e.g.
#     static const char PAGE[] PROGMEM = R"HTML(<!doctype html>...)HTML";
# This script finds them in src/*.h and writes a gzip copy next to them, in
# src/gz/<same file name>, as
#     static const uint8_t PAGE_GZ[] PROGMEM = {...};  static const size_t PAGE_GZ_LEN = ...;
# The firmware sends the gzip copy (sendGz() in app_common.h) and the phone's
# browser unpacks it: about 60 % less flash and 2-3 times less to send on the
# Wi-Fi. The readable string is not used any more, so the compiler drops it.
# A file is rewritten only when its pages change (no needless rebuilds).
# Zopfli (pip install zopfli, in PlatformIO's Python) makes the same gzip format
# 4-8 % smaller than gzip -9, but slowly: a page is packed again only when it
# changes (its hash is in the first line of the output). Without zopfli: gzip -9.
import gzip, hashlib, os, re, sys
try:
    import zopfli.gzip as _zg
    PACKER = "zopfli"
except ImportError:
    _zg = None
    PACKER = "gzip9"

try:
    Import("env")  # noqa: F821  (PlatformIO)
    ROOT = env["PROJECT_DIR"]  # noqa: F821
except Exception:  # run by hand: python3 tools/gzpages.py
    ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

SRC = os.path.join(ROOT, "src")
OUT = os.path.join(SRC, "gz")
SKIP = set()   # the pets data (SP_*) is left out below: read by the firmware, not sent as pages
RX = re.compile(rb'static const char (\w+)\[\] PROGMEM = R"(\w*)\((.*?)\)\2";', re.S)


def pack(data):
    if _zg:
        return _zg.compress(data, numiterations=15)   # gzip header with mtime 0, like gzip.compress below
    return gzip.compress(data, compresslevel=9, mtime=0)


def body(name, data):
    z = pack(data)
    rows = [", ".join("0x%02x" % b for b in z[i:i + 24]) for i in range(0, len(z), 24)]
    return ("static const uint8_t %s_GZ[] PROGMEM = {\n%s};\nstatic const size_t %s_GZ_LEN = %d;   // %d bytes before gzip\n"
            % (name, ",\n".join(rows), name, len(z), len(data)))


os.makedirs(OUT, exist_ok=True)

# The computers' sender of Remote Stats (extras/QuasiStats/quasi_stats.py) is served by the
# board (/rstat/quasi_stats.py): wrapped here as a page, src/rstat_agent.h, packed below.
_agent = os.path.join(ROOT, "extras", "QuasiStats", "quasi_stats.py")
if os.path.exists(_agent):
    _a = open(_agent, "rb").read()
    _h = (b"// Made by tools/gzpages.py from extras/QuasiStats/quasi_stats.py: edit that file, not this one.\n#pragma once\n"
          b"static const char RSTAT_AGENT[] PROGMEM = R\"PY(" + _a + b")PY\";\n#include \"gz/rstat_agent.h\"\n")
    _o = os.path.join(SRC, "rstat_agent.h")
    if not os.path.exists(_o) or open(_o, "rb").read() != _h:
        open(_o, "wb").write(_h)
# the pages of the apps that work only with the microSD go to the card instead (tools/sdpages.py)
sys.path.insert(0, os.path.join(ROOT, "tools"))
import sdpages
total = packed = 0
for fn in sorted(os.listdir(SRC)):
    if not fn.endswith(".h"):
        continue
    src = open(os.path.join(SRC, fn), "rb").read()
    found = [(m.group(1).decode(), m.group(3)) for m in RX.finditer(src) if m.group(1).decode() not in SKIP and not m.group(1).startswith(b"SP_")]
    pages = [(n, d) for n, d in found if not sdpages.is_sd(fn, n)]
    if not pages:
        if found:                       # all on the microSD: an empty header (the old arrays go away)
            t = "// Made by tools/gzpages.py: the page of src/%s is on the microSD (tools/sdpages.py).\n#pragma once\n" % fn
            p = os.path.join(OUT, fn)
            if not os.path.exists(p) or open(p).read() != t:
                open(p, "w").write(t)
        continue
    h = hashlib.sha1(PACKER.encode() + b"".join(n.encode() + d for n, d in pages)).hexdigest()[:16]
    path = os.path.join(OUT, fn)
    old = open(path).read() if os.path.exists(path) else None
    first = "// Made by tools/gzpages.py from src/%s: do not edit (edit the page in %s). %s %s\n" % (fn, fn, PACKER, h)
    for name, data in pages:
        total += len(data)
    if old and old.startswith(first):   # unchanged: no need to pack it again
        packed += sum(int(x) for x in re.findall(r"_GZ_LEN = (\d+);", old))
        continue
    text = first + "#pragma once\n"
    for name, data in pages:
        text += body(name, data)
        if name == "USB_HTML":   # the USB Transfer page also as a file, to publish or open by itself
            out = os.path.join(ROOT, "tools", "usb-transfer", "QuasiPC-USB-Transfer.html")
            os.makedirs(os.path.dirname(out), exist_ok=True)
            if not os.path.exists(out) or open(out, "rb").read() != data:
                open(out, "wb").write(data)
    packed += sum(int(x) for x in re.findall(r"_GZ_LEN = (\d+);", text))
    open(path, "w").write(text)
print("gzpages (%s): web pages %.1f KB -> %.1f KB" % (PACKER, total / 1024, packed / 1024))

# The browser's icons (assets/icons/, already small PNGs: not packed again), served by
# appShellRoutes() at /favicon.ico (the 32 px PNG inside an .ico, which every browser
# asks by itself) and /apple-touch-icon.png (iPhone and iPad home screen, 180 px).
_ic = os.path.join(ROOT, "assets", "icons")
if os.path.exists(os.path.join(_ic, "favicon-32.png")):
    import struct
    _fav = open(os.path.join(_ic, "favicon-32.png"), "rb").read()
    _ico = struct.pack("<HHHBBBBHHII", 0, 1, 1, 32, 32, 0, 0, 1, 32, len(_fav), 22) + _fav
    _apl = open(os.path.join(_ic, "apple-touch-icon.png"), "rb").read()

    def _arr(name, d):
        rows = [", ".join("0x%02x" % b for b in d[i:i + 24]) for i in range(0, len(d), 24)]
        return "static const uint8_t %s[] PROGMEM = {\n%s};\nstatic const size_t %s_LEN = %d;\n" % (name, ",\n".join(rows), name, len(d))
    _t = ("// Made by tools/gzpages.py from assets/icons/: do not edit (replace the PNGs there).\n#pragma once\n"
          + _arr("FAVICON_ICO", _ico) + _arr("APPLE_ICON_PNG", _apl))
    _o = os.path.join(OUT, "icons.h")
    if not os.path.exists(_o) or open(_o).read() != _t:
        open(_o, "w").write(_t)
    print("gzpages: icons %d + %d bytes" % (len(_ico), len(_apl)))

# the JavaScript of the pages must at least parse (tools/jscheck.py)
import importlib.util
_spec = importlib.util.spec_from_file_location("jscheck", os.path.join(ROOT, "tools", "jscheck.py"))
_js = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(_js)
if _js.check(ROOT):
    sys.stderr.write("gzpages: a page script has a syntax error (see above): fix it before uploading\n")
    try:
        env.Exit(1)  # noqa: F821
    except NameError:
        sys.exit(1)
