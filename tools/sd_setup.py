#!/usr/bin/env python3
# Sets up the board's microSD over the USB cable, after flashing QuasiOS: everything a
# new install needs, in one go.
#   1. the files of sd-card/ (intro logos, e-ink pictures, README), with this board's
#      QuasiOS-BT in /.sys/runtime/quasios-bt.bin (Blue Radar, the Bluetooth apps);
#   2. every game and app of examples/script-apps/, through the App Installer
#      (tools/app_install.py: the board checks them and approves their permissions).
#      An app already on the card is installed again: its data/ stays.
# QuasiOS must be running, a microSD in the board and the serial monitor closed.
#
#   python3 tools/sd_setup.py                  QuasiPC (ESP32-C6)
#   python3 tools/sd_setup.py --board s3       Waveshare ESP32-S3-LCD-1.47 (tools/boards.py)
#   --port /dev/ttyACM0                        (default: the first ttyACM/ttyUSB found)
#   --apps-only / --files-only                 only step 2 / only step 1
import glob, os, sys, time

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(root, "tools"))
import boards                                   # noqa: E402
import sd_send                                  # noqa: E402
import app_install                              # noqa: E402


def opt(args, name):
    if name in args:
        i = args.index(name)
        v = args[i + 1]
        del args[i:i + 2]
        return v
    return None


def main():
    args = sys.argv[1:]
    port = opt(args, "--port")
    b = opt(args, "--board")
    sfx = "_" + b if b else ""
    if sfx not in boards.FLAGS:
        sys.exit("unknown board: %s (known: %s)" % (b, ", ".join(s[1:] for s in boards.FLAGS if s)))
    files, apps = "--apps-only" not in args, "--files-only" not in args
    bt = boards.card_bin(root, sfx)
    if files and not os.path.exists(bt):
        sys.exit("no QuasiOS-BT for this board yet: build it first (pio run -e quasios%s)" % sfx)

    s = sd_send.open_port(port)
    time.sleep(5)                       # opening the port restarts the board: let QuasiOS start
    s.reset_input_buffer()
    l = sd_send.command(s, "df", "microSD")
    if "not mounted" in l:
        sys.exit("the board has no microSD (or can't read it): put one in (FAT32) and restart the board")

    if files:
        base = os.path.join(root, "sd-card")
        todo = []
        for d, _, fs in os.walk(base):
            for f in sorted(fs):
                p = os.path.join(d, f)
                rel = "/" + os.path.relpath(p, base).replace(os.sep, "/")
                todo.append((bt if rel == "/.sys/runtime/quasios-bt.bin" else p, rel))
        t0, n = time.time(), 0
        for i, (p, rel) in enumerate(todo):
            print("\r1/2 system files: %d of %d" % (i + 1, len(todo)), end="", flush=True)
            sd_send.send(s, open(p, "rb").read(), rel, quiet=True)
            n += os.path.getsize(p)
        print("\r1/2 system files: %d (%.1f MB) in %.0f s" % (len(todo), n / 1e6, time.time() - t0))
        pend = boards.pending(root, sfx)
        if os.path.exists(pend):
            os.remove(pend)

    if apps:
        zips = sorted(glob.glob(os.path.join(root, "examples", "script-apps", "*.zip")))
        print("2/2 games and apps: %d" % len(zips))
        for z in zips:
            app_install.install(s, z)
    print("microSD ready")


if __name__ == "__main__":
    main()
