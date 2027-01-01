#!/usr/bin/env python3
# Sets up the board's microSD over the USB cable, after flashing QuasiOS: everything a
# new install needs, in one go.
#   1. the files of sd-card/ (intro logos, e-ink pictures, README), with this board's
#      QuasiOS-BT in /.sys/runtime/quasios-bt.bin (Blue Radar, the Bluetooth apps);
#   2. every game and app of examples/script-apps/, through the App Installer
#      (tools/app_install.py: the board checks them and approves their permissions).
#      An app already on the card with the same files is skipped; an older one is installed
#      again: its data/ stays.
# What is already on the card is not sent again, so after an interruption just run it again.
# (The flash and the card in one go: tools/install.py)
# QuasiOS must be running, a microSD in the board and the serial monitor closed.
#
#   python3 tools/sd_setup.py                  QuasiPC (ESP32-C6)
#   python3 tools/sd_setup.py --board s3       Waveshare ESP32-S3-LCD-1.47 (tools/boards.py)
#   --port /dev/ttyACM0                        (default: the first ttyACM/ttyUSB found)
#   --again                                 send everything, also what looks already there
#                                           (the check is on the names and sizes)
#   --apps-only / --files-only                 only step 2 / only step 1
import glob, json, os, re, sys, time
try:
    from termios import error as TtyError       # the cable pulled out while the port is in use
except ImportError:
    TtyError = OSError                          # (Windows)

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


def listing(s, folder):
    """{name: size} of the files in a folder of the microSD."""
    s.reset_input_buffer()
    s.write(("ls -a /sd%s\n" % folder.rstrip("/")).encode())
    b, last, end = b"", time.time(), time.time() + 6
    while time.time() < end and not (b and time.time() - last > 0.4):
        if s.in_waiting:
            b += s.read(s.in_waiting)
            last = time.time()
        else:
            time.sleep(0.02)
    out = {}
    for l in b.decode("utf-8", "replace").splitlines():
        m = re.match(r"\s*(\d+)\s\s(\S.*)$", l)
        if m:
            out[m.group(2).strip()] = int(m.group(1))
    return out


def connect(port):
    """The console of a running QuasiOS with its microSD, waiting for both (also for a board
    unplugged and plugged back in)."""
    told, end = False, time.time() + 900
    while time.time() < end:
        s = None
        try:
            s = sd_send.open_port(port)
            time.sleep(5)                   # opening the port restarts the board: let QuasiOS start
            for _ in range(8):              # (slower when the card doesn't answer)
                s.reset_input_buffer()
                s.write(b"df\n")
                t = time.time() + 5
                while time.time() < t:
                    l = sd_send.line(s)
                    if l.startswith("microSD:"):
                        if "not mounted" not in l:
                            return s
                        raise OSError("no card")
        except (OSError, SystemExit, TtyError):       # (serial errors are OSErrors)
            pass
        if s:
            try:
                s.close()
            except (OSError, TtyError):
                pass
        if not told:
            told = True
            print("\nThe microSD doesn't answer. Unplug the board, wait 5 seconds and plug it back in:\n"
                  "the copy goes on by itself from where it was.", flush=True)
        time.sleep(3)
    sys.exit("the microSD still doesn't answer (is it in, and FAT32?): run this again when it does")


class Link:
    """Runs a step of the copy again, on a new connection, when the card or the cable fail."""
    def __init__(self, port):
        self.port, self.s, self.fails = port, connect(port), 0

    def run(self, what, step):
        for k in range(5):
            try:
                return step(self.s)
            except (OSError, SystemExit, TtyError) as e:
                self.fails += 1
                print("\n%s: %s: trying again" % (what, e), flush=True)
                try:
                    self.s.close()
                except (OSError, TtyError):
                    pass
                self.s = connect(self.port)
        sys.exit("%s could not be written, 5 times: the microSD (or its contact, or the power) has a problem" % what)


def main():
    args = sys.argv[1:]
    port = opt(args, "--port")
    b = opt(args, "--board")
    sfx = "_" + b if b else ""
    if sfx not in boards.FLAGS:
        sys.exit("unknown board: %s (known: %s)" % (b, ", ".join(s[1:] for s in boards.FLAGS if s)))
    again = "--again" in args
    files, apps = "--apps-only" not in args, "--files-only" not in args
    bt = boards.card_bin(root, sfx)
    if files and not os.path.exists(bt):
        sys.exit("no QuasiOS-BT for this board yet: build it first (pio run -e quasios%s)" % sfx)

    k = Link(port)
    if files:
        base = os.path.join(root, "sd-card")
        todo = []
        for d, _, fs in os.walk(base):
            for f in sorted(fs):
                p = os.path.join(d, f)
                rel = "/" + os.path.relpath(p, base).replace(os.sep, "/")
                todo.append((bt if rel == "/.sys/runtime/quasios-bt.bin" else p, rel))
        if not any(rel == "/.sys/runtime/quasios-bt.bin" for _, rel in todo):   # (the C6 was never built here)
            todo.append((bt, "/.sys/runtime/quasios-bt.bin"))
        have = {d: k.run("reading the card", lambda s: listing(s, d)) for d in {os.path.dirname(rel) for _, rel in todo}}
        todo = [(p, rel) for p, rel in todo if again or rel.endswith("quasios-bt.bin")     # always: the same size can hide another build
                or have[os.path.dirname(rel)].get(os.path.basename(rel)) != os.path.getsize(p)]
        t0, n = time.time(), 0
        for i, (p, rel) in enumerate(todo):
            print("\r1/2 system files: %d of %d" % (i + 1, len(todo)), end="", flush=True)
            k.run(rel, lambda s: sd_send.send(s, open(p, "rb").read(), rel, quiet=True))
            n += os.path.getsize(p)
        print("\r1/2 system files: %d (%.1f MB) in %.0f s" % (len(todo), n / 1e6, time.time() - t0))
        pend = boards.pending(root, sfx)
        if os.path.exists(pend):
            os.remove(pend)

    if apps:
        zips = sorted(glob.glob(os.path.join(root, "examples", "script-apps", "*.zip")))
        print("2/2 games and apps: %d" % len(zips))
        for z in zips:
            fl = app_install.files_of(z)
            d = "/.sys/apps/" + json.loads(dict(fl)["app.json"])["id"]
            on = k.run("reading the card", lambda s: listing(s, d))
            if not again and ".ok" in on and all(on.get(n) == len(c) for n, c in fl):
                print("%s: already there" % os.path.basename(z)[:-4])
                continue
            k.run(os.path.basename(z), lambda s: app_install.install(s, z))
    print("microSD ready" + (" (%d interruptions on the way)" % k.fails if k.fails else ""))


if __name__ == "__main__":
    main()
