// Made by tools/gzpages.py from extras/QuasiStats/quasi_stats.py: edit that file, not this one.
#pragma once
static const char RSTAT_AGENT[] PROGMEM = R"PY(#!/usr/bin/env python3
# QuasiStats: sends this computer's CPU, RAM, GPU, battery and disks to QuasiPC,
# whose screen shows them (QuasiPC > Apps > Remote Stats).
#
# Once, to pair it (QuasiPC: Apps > ESP Server > Turn on, then "Pair a device";
# the PIN is on the page and on the board's screen):
#     python3 quasi_stats.py --pair my-pc 123456
# Then, to send (every 3 s; Ctrl+C stops it):
#     python3 quasi_stats.py
# Options:
#     --host 192.168.4.1   QuasiPC's address, if quasipc.local doesn't work (Windows
#                          without Bonjour, some Android phones)
#     --every 3            seconds between two sends (1-60)
#     --disks C,D          which disks (labels or mount points); default: up to 4
#     --once               print what it would send and stop (a test)
# Linux works with Python 3 alone; Windows and macOS need psutil:
#     pip install psutil
# The GPU: NVIDIA (nvidia-smi) and AMD on Linux. The key is kept in
# ~/.quasi_stats.json (pairing again with the same name gives a new one).
# Start it with the computer: Windows, a shortcut to "pythonw quasi_stats.py" in
# shell:startup; Linux, a systemd user service or the desktop's autostart; macOS,
# a LaunchAgent.
import argparse, glob, json, os, re, shutil, socket, subprocess, sys, time
import urllib.error, urllib.parse, urllib.request

try:
    import psutil
except ImportError:
    psutil = None

CONF = os.path.join(os.path.expanduser("~"), ".quasi_stats.json")
WIN = sys.platform.startswith("win")
MAC = sys.platform == "darwin"


# ---------- the figures ----------
_prev = None
def cpu():
    global _prev
    if psutil:
        return psutil.cpu_percent(None)
    try:
        with open("/proc/stat") as f:
            v = [int(x) for x in f.readline().split()[1:]]
    except OSError:
        return None
    idle, tot = v[3] + (v[4] if len(v) > 4 else 0), sum(v[:8])
    p, _prev = _prev, (idle, tot)
    if not p or tot == p[1]:
        return None
    return 100.0 * (1 - (idle - p[0]) / (tot - p[1]))


def ram():
    if psutil:
        return psutil.virtual_memory().percent
    try:
        m = {}
        with open("/proc/meminfo") as f:
            for line in f:
                k, v = line.split(":", 1)
                m[k] = int(v.split()[0])
        return 100.0 * (1 - m["MemAvailable"] / m["MemTotal"])
    except (OSError, KeyError, ValueError):
        return None


_nvsmi = shutil.which("nvidia-smi")
def gpu():
    global _nvsmi
    if _nvsmi:
        try:
            out = subprocess.run([_nvsmi, "--query-gpu=utilization.gpu", "--format=csv,noheader,nounits"],
                                 capture_output=True, text=True, timeout=3).stdout
            vals = [float(x) for x in out.split() if x.strip()]
            if vals:
                return max(vals)
        except (OSError, ValueError, subprocess.SubprocessError):
            pass
        _nvsmi = None   # not working: don't ask again
    for p in glob.glob("/sys/class/drm/card*/device/gpu_busy_percent"):   # AMD on Linux
        try:
            with open(p) as f:
                return float(f.read())
        except (OSError, ValueError):
            pass
    return None


def bat():
    if psutil and hasattr(psutil, "sensors_battery"):
        try:
            b = psutil.sensors_battery()
            return b.percent if b else None
        except Exception:
            return None
    for p in glob.glob("/sys/class/power_supply/BAT*/capacity"):
        try:
            with open(p) as f:
                return float(f.read())
        except (OSError, ValueError):
            pass
    return None


SKIP_FS = {"squashfs", "tmpfs", "devtmpfs", "overlay", "proc", "sysfs", "iso9660", "udf", "autofs", "ramfs"}
SKIP_AT = ("/boot", "/snap", "/run", "/var/lib", "/sys", "/proc", "/dev", "/System/Volumes", "/private/var")


def _mounts():
    """(mount point, device) of the real disks."""
    out = []
    if psutil:
        for p in psutil.disk_partitions(all=False):
            if p.fstype.lower() in SKIP_FS or (WIN and ("cdrom" in p.opts or not p.fstype)):
                continue
            out.append((p.mountpoint, p.device))
    else:
        try:
            with open("/proc/mounts") as f:
                for line in f:
                    dev, at, fs = line.split()[:3]
                    if dev.startswith("/dev/") and not dev.startswith("/dev/loop") and fs not in SKIP_FS:
                        out.append((at.replace("\\040", " "), dev))
        except OSError:
            pass
    seen, res = set(), []
    for at, dev in out:
        if at != "/" and at.startswith(SKIP_AT):
            continue
        if dev in seen:          # the same partition mounted twice (btrfs subvolumes...)
            continue
        seen.add(dev)
        res.append(at)
    return res


def _label(at):
    if WIN:
        return at[:1].upper()                      # C:\ -> C
    if at == "/":
        return "SYS"
    if at == "/home":
        return "HOM"
    s = re.sub(r"[^A-Za-z0-9]", "", os.path.basename(at.rstrip("/"))).upper()
    return s[:3] or "DSK"


def disks(want):
    res, used = [], set()
    for at in _mounts():
        lab = _label(at)
        if want and lab not in want and at not in want:
            continue
        base, i = lab, 2
        while lab in used:                         # two "DAT": DAT, DA2
            lab = base[:2] + str(i)
            i += 1
        try:
            u = shutil.disk_usage(at)
        except OSError:
            continue
        if not u.total:
            continue
        used.add(lab)
        res.append((lab, 100.0 * u.used / u.total))
        if len(res) == 4:
            break
    return res


def text(every, want):
    parts = []
    for k, v in (("cpu", cpu()), ("ram", ram()), ("gpu", gpu()), ("bat", bat())):
        if v is not None:
            parts.append("%s=%d" % (k, round(v)))
    for lab, v in disks(want):
        parts.append("disk.%s=%d" % (lab, round(v)))
    parts.append("every=%d" % every)
    return " ".join(parts)


# ---------- talking to QuasiPC ----------
def load():
    try:
        with open(CONF) as f:
            return json.load(f)
    except (OSError, ValueError):
        return {}


def save(c):
    with open(CONF, "w") as f:
        json.dump(c, f)
    try:
        os.chmod(CONF, 0o600)
    except OSError:
        pass


def post(host, path, key=None, timeout=5):
    req = urllib.request.Request("http://%s%s" % (host, path), data=b"", method="POST")
    if key:
        req.add_header("Authorization", "Bearer " + key)
    with urllib.request.urlopen(req, timeout=timeout) as r:
        return r.status, r.read().decode("utf-8", "replace")


def resolve(host):
    """quasipc.local looked up once (mDNS can take seconds on some systems)."""
    try:
        return socket.gethostbyname(host)
    except OSError:
        return host


def main():
    ap = argparse.ArgumentParser(description="Sends this computer's CPU, RAM, GPU and disks to QuasiPC (Remote Stats).")
    ap.add_argument("--pair", nargs=2, metavar=("NAME", "PIN"), help="pair with QuasiPC once (the PIN from ESP Server > Pair a device)")
    ap.add_argument("--host", help="QuasiPC's address (default quasipc.local, or the one used to pair)")
    ap.add_argument("--every", type=int, default=3, help="seconds between two sends (1-60)")
    ap.add_argument("--disks", help="disks to send, e.g. C,D or /,/home (default: up to 4)")
    ap.add_argument("--once", action="store_true", help="print the figures and stop")
    a = ap.parse_args()
    every = max(1, min(60, a.every))
    want = set(x.strip().upper() if len(x.strip()) <= 3 else x.strip() for x in a.disks.split(",")) if a.disks else set()
    cpu()                                          # the first CPU reading only starts the count
    if a.once:
        time.sleep(1)
        print(text(every, want))
        return
    c = load()
    host = a.host or c.get("host") or "quasipc.local"
    if a.pair:
        name, pin = a.pair
        if not re.fullmatch(r"[A-Za-z0-9._-]{1,24}", name) or name.startswith("."):
            sys.exit("Name: 1-24 letters, digits, . _ - (not starting with a dot)")
        try:
            st, key = post(host, "/dev/pair?" + urllib.parse.urlencode({"name": name, "pin": pin}))
        except urllib.error.HTTPError as e:
            sys.exit("QuasiPC said no (%d): %s" % (e.code, e.read().decode("utf-8", "replace")))
        except OSError as e:
            sys.exit("QuasiPC not reached at %s (%s): try --host <its address>" % (host, e))
        key = key.strip()
        if not re.fullmatch(r"[0-9a-fA-F]{32}", key):
            sys.exit("Unexpected answer: " + key[:80])
        save({"host": host, "name": name, "key": key})
        print("Paired as %s. Now run: python3 %s" % (name, os.path.basename(sys.argv[0])))
        return
    if not c.get("key"):
        sys.exit("Not paired yet: python3 %s --pair <name> <PIN>" % os.path.basename(sys.argv[0]))
    if not psutil and (WIN or MAC):
        sys.exit("This system needs psutil: pip install psutil")
    ip, state, fails = resolve(host), "", 0
    print("Sending to %s (%s) as %s every %d s. Ctrl+C stops." % (host, ip, c["name"], every))
    while True:
        t0 = time.time()
        msg = ""
        try:
            post(ip, "/dev/stats?" + urllib.parse.urlencode({"t": text(every, want)}), c["key"])
            msg, fails = "sending", 0
        except urllib.error.HTTPError as e:
            msg = {401: "the key is not valid any more: pair again (--pair)", 403: "QuasiPC's owner must give this computer the Send permission",
                   503: "the ESP Server is off on QuasiPC (Apps > ESP Server)"}.get(e.code, "QuasiPC answered %d" % e.code)
        except OSError:
            fails += 1
            msg = "QuasiPC not reached, trying again"
            if fails % 5 == 0:
                ip = resolve(host)                 # its address may have changed
        if msg != state:
            print(time.strftime("%H:%M:%S"), msg, flush=True)
            state = msg
        time.sleep(max(0.2, every - (time.time() - t0)) if not fails else min(30, every * (1 + fails)))


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
)PY";
#include "gz/rstat_agent.h"
