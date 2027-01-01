# PlatformIO post-build script of QuasiOS: after every build, the files of an update
# in release/ (BOARD = BOARD_ID of src/board.h, e.g. quasipc-c6):
#   quasios-BOARD.bin           QuasiOS (.pio/build/quasios/firmware.bin)
#   quasios-bt-BOARD.bin        QuasiOS-BT built together with it
#   quasios-update-BOARD.zip    the two as quasios.bin + quasios-bt.bin, for "choose a file"
#   TAG                         the release's name: b<yyyymmdd>-<hhmmss>, the build's time
# Publish them on GitHub with  python3 tools/release.py : the boards download the two
# .bin by themselves (Apps > Tools > Firmware Update); the zip is for people whose
# board has no internet. The board checks every file (this chip, this board, whole).
# Other boards (tools/boards.py): the same files in release/<board id>/. NOTE: one GitHub
# release carries one build time (its tag), and a board looks for its QuasiOS-BT under
# the tag of its own build: the boards of one release are built together, with one build
# time, by tools/build_all.py; tools/release.py leaves out the others.
import csv, os, re, sys, zipfile

Import("env")  # noqa: F821

root = env["PROJECT_DIR"]  # noqa: F821
sys.path.insert(0, os.path.join(root, "tools"))
import boards                                  # noqa: E402
SFX = boards.suffix(env["PIOENV"])             # noqa: F821
MON = "JanFebMarAprMayJunJulAugSepOctNovDec"


def board_id():
    return boards.board_id(root, SFX)


def build_of(path):          # the build's time, from the identity card inside the file (runtime.h FW_MARK)
    m = re.search(rb"\x02QOSFW1\|(\w+)\|([^|]+)\|([^|]+)\|\x03", open(path, "rb").read())
    return m.group(3).decode() if m else ""


def tag_of(build):           # "Dec  4 2026 18:04:41" -> "b20261204-180441" (as fwu::tagOf on the board)
    m = re.match(r"(\w{3})\s+(\d+)\s+(\d{4})\s+(\d+):(\d+):(\d+)", build)
    if not m:
        return ""
    mon = MON.index(m.group(1)) // 3 + 1
    return "b%s%02d%02d-%02d%02d%02d" % (m.group(3), mon, int(m.group(2)), int(m.group(4)), int(m.group(5)), int(m.group(6)))


def flash_map():  # what  pio run -e loader -t upload  and  pio run -t upload  write, in one go
    parts = {}
    path = os.path.join(root, env.GetProjectOption("board_build.partitions"))  # noqa: F821
    for row in csv.reader(open(path)):
        row = [c.strip() for c in row]
        if len(row) >= 5 and not row[0].startswith("#"):
            parts[row[0]] = row[3]
    boot = "0x1000" if boards.CHIPS.get(SFX) == "esp32" else "0x0"   # the classic ESP32's bootloader sits at 0x1000
    return [(boot, "bootloader.bin"), ("0x8000", "partitions.bin"), ("0xe000", "boot_app0.bin"),
            (parts["factory"], "loader.bin"), (parts["app0"], "quasios.bin")]


FLASH = flash_map()
CHIP = boards.CHIPS.get(SFX, "esp32c6")


def usb_zip(out, b, build, osb):     # first install over USB, without PlatformIO (esptool or a web flasher)
    bdir = os.path.join(root, ".pio", "build")
    fw = env.PioPlatform().get_package_dir("framework-arduinoespressif32") or ""  # noqa: F821
    src = {"bootloader.bin": os.path.join(bdir, "quasios" + SFX, "bootloader.bin"),
           "partitions.bin": os.path.join(bdir, "quasios" + SFX, "partitions.bin"),
           "boot_app0.bin": os.path.join(fw, "tools", "partitions", "boot_app0.bin"),
           "loader.bin": os.path.join(bdir, "loader" + SFX, "firmware.bin"),
           "quasios.bin": osb}
    miss = [n for n, p in src.items() if not os.path.exists(p)]
    if miss:
        print("mkupdate: no quasios-usb-%s.zip (missing %s: build the loader too, pio run -e loader%s)" % (b, ", ".join(miss), SFX))
        return
    if os.path.getmtime(src["loader.bin"]) < os.path.getmtime(os.path.join(root, "src", "loader", "loader.cpp")):
        print("mkupdate: WARNING the loader build is older than src/loader/loader.cpp: pio run -e loader%s" % SFX)
    args = " ".join("%s %s" % (a, n) for a, n in FLASH)
    readme = ("QuasiOS for %s, built %s: first install over USB\n\n"
              "Writes the whole program side of the flash: bootloader, partition table,\n"
              "the loader and QuasiOS. Needed once per board (or to repair it).\n\n"
              "esptool (pip install esptool), the board on USB:\n"
              "  esptool.py --chip %s --baud 460800 write_flash %s\n\n"
              "Or in Chrome/Edge: https://espressif.github.io/esptool-js/ > Connect,\n"
              "then add the five files at these addresses:\n%s\n\n"
              "Then copy quasios-sdcard-%s.zip to the microSD and power the board.\n"
              "Full guide: docs/INSTALL.md in the project.\n" %
              (b, build, CHIP, args, "\n".join("  %-8s %s" % (a, n) for a, n in FLASH), b))
    z = os.path.join(out, "quasios-usb-%s.zip" % b)
    with zipfile.ZipFile(z + ".tmp", "w", zipfile.ZIP_DEFLATED) as zf:
        for a, n in FLASH:
            zf.write(src[n], n)
        zf.writestr("README.txt", readme)
        zf.writestr("flash.sh", "#!/bin/sh\n# QuasiOS first install: ./flash.sh [port]\ncd \"$(dirname \"$0\")\"\n"
                    "esptool.py --chip %s ${1:+--port $1} --baud 460800 write_flash %s\n" % (CHIP, args))
        zf.writestr("flash.bat", "@echo off\r\nrem QuasiOS first install: flash.bat [COM port]\r\ncd /d \"%%~dp0\"\r\n"
                    "if \"%%1\"==\"\" (esptool --chip %s --baud 460800 write_flash %s) else "
                    "(esptool --chip %s --port %%1 --baud 460800 write_flash %s)\r\n" % (CHIP, args, CHIP, args))
    os.replace(z + ".tmp", z)


def sd_zip(out, b, btb):             # the microSD's contents, with the QuasiOS-BT of this build
    sd = os.path.join(root, "sd-card")
    z = os.path.join(out, "quasios-sdcard-%s.zip" % b)
    with zipfile.ZipFile(z + ".tmp", "w", zipfile.ZIP_DEFLATED) as zf:
        for d, _, fs in os.walk(sd):
            for f in sorted(fs):
                p = os.path.join(d, f)
                rel = os.path.relpath(p, sd)
                if not re.match(r"\.sys/runtime/quasios-bt.*\.bin$", rel.replace(os.sep, "/")):   # this board's: below
                    zf.write(p, rel)
        if os.path.exists(btb):
            zf.write(btb, ".sys/runtime/quasios-bt.bin")
    os.replace(z + ".tmp", z)


def apps_zip(out):                   # the example script apps and games, each a .zip for the App Installer
    ex = os.path.join(root, "examples", "script-apps")
    # each one must pass the App Installer's checks (tools/app_install.py), or the
    # users of the release can't install it (it happened: descriptions over 300 characters)
    import json as _j
    bad = []
    for f in sorted(os.listdir(ex)):
        if not f.endswith(".zip"):
            continue
        try:
            with zipfile.ZipFile(os.path.join(ex, f)) as az:   # read as the installer does: one top folder = its content
                items = [i for i in az.infolist() if not i.is_dir() and not re.search(r"(^|/)(__MACOSX|\.)", i.filename)]
                tops = {i.filename.split("/")[0] if "/" in i.filename else "" for i in items}
                cut = len(next(iter(tops))) + 1 if len(tops) == 1 and "" not in tops else 0
                items = [i for i in items if "/" not in i.filename[cut:]]
                names = [i.filename[cut:] for i in items]
                m = _j.loads(az.read(items[names.index("app.json")]))
                sizes = [i.file_size for i in items]
        except Exception as e:
            bad.append("%s: %s" % (f, e)); continue
        for k, n in (("name", 24), ("description", 300), ("author", 40), ("version", 12), ("category", 20)):
            v = m.get(k, "")
            if not isinstance(v, str) or len(v) > n or (k == "name" and not v):
                bad.append('%s: "%s" longer than %d characters' % (f, k, n))
        if "main.lua" not in names or len(names) > 64 or sum(sizes) > 32 << 20 or max(sizes) > 16 << 20:
            bad.append("%s: no main.lua, or more than 64 files / 16 MB each / 32 MB in all" % f)
    for f in sorted(os.listdir(ex)):     # the .zip is made by hand: not older than the app's folder (it happened with Torch)
        d = os.path.join(ex, f[:-4])
        if f.endswith(".zip") and os.path.isdir(d):
            with zipfile.ZipFile(os.path.join(ex, f)) as z1:
                inz = {os.path.basename(n): z1.read(n) for n in z1.namelist() if not n.endswith("/")}
            dirf = {n: open(os.path.join(d, n), "rb").read() for n in os.listdir(d) if os.path.isfile(os.path.join(d, n))}
            if inz != dirf:
                bad.append("%s: not the same files as its folder, zip it again (%s)" % (f, ", ".join(sorted(n for n in set(inz) | set(dirf) if inz.get(n) != dirf.get(n)))))
    if bad:
        raise SystemExit("mkupdate: these apps are not ready for a release:\n  " + "\n  ".join(bad))
    z = os.path.join(out, "quasios-script-apps.zip")
    with zipfile.ZipFile(z + ".tmp", "w", zipfile.ZIP_STORED) as zf:
        for f in sorted(os.listdir(ex)):
            if f.endswith(".zip"):
                zf.write(os.path.join(ex, f), f)
        zf.writestr("README.txt", "Script apps for QuasiOS. Don't unzip them: install each .zip from the NAS page,\n"
                    "Apps > Tools > App Installer (master), or over USB: python3 tools/app_install.py <app.zip>\n")
    os.replace(z + ".tmp", z)


def make(source, target, env):
    osb = os.path.join(root, ".pio", "build", "quasios" + SFX, "firmware.bin")
    btb = boards.card_bin(root, SFX)   # with the apps' pages (tools/sdpages.py)
    if not os.path.exists(osb):
        return
    b = board_id()
    out = boards.release_dir(root, SFX)
    os.makedirs(out, exist_ok=True)
    for f in os.listdir(out):            # only the latest build's files
        if f.startswith("quasios") or f == "TAG":
            os.remove(os.path.join(out, f))
    build = build_of(osb)
    tag = tag_of(build)
    with open(osb, "rb") as i, open(os.path.join(out, "quasios-%s.bin" % b), "wb") as o:
        o.write(i.read())
    if os.path.exists(btb):
        with open(btb, "rb") as i, open(os.path.join(out, "quasios-bt-%s.bin" % b), "wb") as o:
            o.write(i.read())
    readme = ("QuasiOS for %s, built %s\n\n"
              "Install: NAS page > Apps > Tools > Firmware Update (master), choose this zip.\n"
              "The board checks the files, restarts into its loader and copies the new\n"
              "version (about a minute: don't unplug it). The previous version stays on the\n"
              "microSD to go back to.\n" % (b, build))
    z = os.path.join(out, "quasios-update-%s.zip" % b)
    with zipfile.ZipFile(z + ".tmp", "w", zipfile.ZIP_STORED) as zf:   # stored: any browser opens it
        zf.write(osb, "quasios.bin")
        if os.path.exists(btb):
            zf.write(btb, "quasios-bt.bin")
        zf.writestr("README.txt", readme)
    os.replace(z + ".tmp", z)
    usb_zip(out, b, build, osb)
    sd_zip(out, b, btb)
    apps_zip(out)
    open(os.path.join(out, "TAG"), "w").write(tag + "\n" + build + "\n")
    print("mkupdate: %s/ ready for %s, %s%s" % (os.path.relpath(out, root), b, tag,
          " (publish: python3 tools/release.py)" if not SFX else " (published with the same tag only: tools/build_all.py)"))


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", make)  # noqa: F821
