#!/usr/bin/env python3
# The certificates of the board's HTTPS calls (src/certs.h), from the framework's own list
# (ESP-IDF's bundle of the Mozilla roots, inside libmbedtls.a: about 67 KB).
#   - src/gz/certs.h       the few roots built into the firmware (CERTS_BUILTIN, ~8 KB): the
#                          ones of the sites QuasiOS calls by itself, and the most common ones
#   - assets/certs/roots.bin   the whole list, for the microSD (/.sys/certs/roots.bin): the
#                          NAS page saves it there (Settings > System), the board reads one
#                          root from it only when a site needs one that is not built in
# Run it again after updating the framework (the list changes with it):
#   python3 tools/certs.py
# The format, the framework's: a table of uint32 offsets (little endian; the first one / 4 =
# how many), then at each offset uint16 name length, uint16 key length, the subject (DER),
# the public key (DER).
import glob, os, re, struct, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PIO = os.path.expanduser("~/.platformio/packages")
# the sites QuasiOS calls by itself (checked with openssl, 2026-12): GitHub (USERTrust ECC; its
# downloads ISRG), Open-Meteo (ISRG), Telegram (Go Daddy G2), TomTom (IdenTrust), Yahoo
# Finance (DigiCert G2); then the roots most sites use (Q Automate calls any address)
KEEP = ["ISRG Root X1", "ISRG Root X2", "USERTrust ECC Certification Authority", "USERTrust RSA Certification Authority",
        "AAA Certificate Services", "Go Daddy Root Certificate Authority - G2", "Starfield Root Certificate Authority - G2",
        "IdenTrust Commercial Root CA 1", "DigiCert Global Root CA", "DigiCert Global Root G2", "DigiCert Global Root G3",
        "GTS Root R1", "GTS Root R4", "Amazon Root CA 1", "Amazon Root CA 4", "GlobalSign Root CA",
        "Microsoft RSA Root Certificate Authority 2017"]


def bundle():
    lib = (glob.glob(os.path.join(PIO, "framework-arduinoespressif32-esp32c6-libs", "lib", "libmbedtls.a")) or [None])[0]
    tc = os.path.join(PIO, "toolchain-riscv32-esp", "bin", "riscv32-esp-elf-")
    if not lib:
        sys.exit("certs: libmbedtls.a of the framework not found")
    with tempfile.TemporaryDirectory() as d:
        subprocess.run([tc + "ar", "x", lib, "x509_crt_bundle.S.obj"], cwd=d, check=True)
        subprocess.run([tc + "objcopy", "-O", "binary", "-j", ".rodata.embedded", "x509_crt_bundle.S.obj", "b.bin"], cwd=d, check=True)
        b = open(os.path.join(d, "b.bin"), "rb").read()
    if len(b) > 4 and struct.unpack_from("<I", b, len(b) - 4)[0] == len(b) - 4:
        b = b[:-4]                  # the length the build appends to an embedded file
    return b


def entries(b):
    n = struct.unpack_from("<I", b, 0)[0] // 4
    for k in range(n):
        o = struct.unpack_from("<I", b, 4 * k)[0]
        nl, kl = struct.unpack_from("<HH", b, o)
        yield b[o + 4:o + 4 + nl], b[o + 4 + nl:o + 4 + nl + kl]


def cn(name):                       # the subject's common name (2.5.4.3), or its organization
    for oid in (b"\x55\x04\x03", b"\x55\x04\x0a"):
        i = name.rfind(oid)
        if i >= 0:
            return name[i + 5:i + 5 + name[i + 4]].decode("latin1")
    return ""


def pack(es):
    head, body = 4 * len(es), b""
    offs = []
    for name, key in es:
        offs.append(head + len(body))
        body += struct.pack("<HH", len(name), len(key)) + name + key
    return struct.pack("<%dI" % len(offs), *offs) + body


b = bundle()
all_ = list(entries(b))
if pack(all_) != b:
    sys.exit("certs: the framework's list has a format this script doesn't know")
picked = [e for e in all_ if cn(e[0]) in KEEP]
missing = set(KEEP) - {cn(e[0]) for e in picked}
if missing:
    sys.exit("certs: not in the framework's list any more: " + ", ".join(sorted(missing)))
small = pack(picked)
os.makedirs(os.path.join(ROOT, "assets", "certs"), exist_ok=True)
open(os.path.join(ROOT, "assets", "certs", "roots.bin"), "wb").write(b)
arr = ",".join(str(x) for x in small)
arr = re.sub(r"((?:\d+,){32})", r"\1\n", arr)
open(os.path.join(ROOT, "src", "gz", "certs.h"), "w").write(
    "// Made by tools/certs.py from the framework's certificate list: do not edit.\n"
    "// %d roots of %d: %s\n#pragma once\nstatic const uint8_t CERTS_BUILTIN[] = {\n%s};\n"
    "static const size_t CERTS_BUILTIN_LEN = %d;\n" % (len(picked), len(all_), ", ".join(cn(e[0]) for e in picked), arr, len(small)))
print("certs: %d roots built in (%d bytes), the whole list (%d, %d bytes) in assets/certs/roots.bin" % (len(picked), len(small), len(all_), len(b)))
