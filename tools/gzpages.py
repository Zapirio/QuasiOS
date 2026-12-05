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
# DOC_APPS (the developer guide) too: the board unpacks it with the inflate of its
# ROM when it writes the plain text to the microSD.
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
total = packed = 0
for fn in sorted(os.listdir(SRC)):
    if not fn.endswith(".h"):
        continue
    src = open(os.path.join(SRC, fn), "rb").read()
    pages = [(m.group(1).decode(), m.group(3)) for m in RX.finditer(src) if m.group(1).decode() not in SKIP and not m.group(1).startswith(b"SP_")]
    if not pages:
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

# The developer guide also as a file of the project (docs/APP_DEVELOPMENT.txt):
# written from DOC_APPS, so the two copies can't drift apart. Edit src/docs_apps.h.
_m = RX.search(open(os.path.join(SRC, "docs_apps.h"), "rb").read())
if _m and _m.group(1) == b"DOC_APPS":
    _out = os.path.join(ROOT, "docs", "APP_DEVELOPMENT.txt")
    if not os.path.exists(_out) or open(_out, "rb").read() != _m.group(3):
        open(_out, "wb").write(_m.group(3))
        print("gzpages: docs/APP_DEVELOPMENT.txt updated from src/docs_apps.h")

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
