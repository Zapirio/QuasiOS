# Copies a file from the PC to the board's microSD over the USB cable, using the
# serial console's "rx <path> <size> <crc32>" command (QuasiOS must be running:
# close the serial monitor first). ~150 KB/s. With no microSD in the board the
# file goes to the internal memory: to install an app use tools/app_install.py,
# which goes through the App Installer and only ever writes on the microSD.
#
#   python3 tools/sd_send.py                       QuasiOS-BT: sd-card/.sys/runtime/quasios-bt.bin
#   python3 tools/sd_send.py <file> <path on SD>   any file, e.g. a backup
#   --port /dev/ttyACM0                            (default: the first ttyACM/ttyUSB found)
#   --board s3                                     another board's QuasiOS-BT (tools/boards.py),
#                                                  e.g. the Waveshare ESP32-S3-LCD-1.47
#
# Sending quasios-bt.bin clears the "QuasiOS-BT CHANGED" notice of the build.
import glob, os, sys, time, zlib
import serial  # pyserial (PlatformIO has it)

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def find_port(port=None):
    port = port or (sorted(glob.glob("/dev/ttyACM*")) + sorted(glob.glob("/dev/ttyUSB*")) + [None])[0]
    if not port:
        sys.exit("no board found on USB (use --port)")
    return port


def open_port(port=None):
    s = serial.Serial(find_port(port), 115200, timeout=5)
    time.sleep(0.5)
    s.reset_input_buffer()
    return s


def line(s):
    return s.readline().decode("utf-8", "replace").strip()


def command(s, cmd, prefix):
    """Runs a console command, returns its first line starting with `prefix`."""
    s.reset_input_buffer()
    s.write((cmd + "\n").encode())
    while True:
        l = line(s)
        if not l:
            sys.exit(f"the board doesn't answer to '{cmd}': is QuasiOS running, and the serial monitor closed?")
        if l.startswith(prefix) and l != cmd:     # (not its own echo)
            return l


def send(s, data, dst, quiet=False):
    """Sends `data` to `dst` on the board with rx; exits on any error."""
    crc = zlib.crc32(data) & 0xFFFFFFFF
    s.reset_input_buffer()
    s.write(f"rx {dst} {len(data)} {crc:08x}\n".encode())
    while True:
        l = line(s)
        if not l:
            sys.exit("the board doesn't answer: is QuasiOS running, and the serial monitor closed?")
        if l.startswith("rx error"):
            sys.exit(l)
        if l == "rx ready":
            break
    t0 = time.time()
    for i in range(0, len(data), 192):          # one block, then wait for its "+" (no flow control on USB serial)
        s.write(data[i:i + 192])
        while True:
            l = line(s)
            if l == "+":
                break
            if l.startswith("rx failed"):
                sys.exit(l)
            if not l:
                sys.exit(f"stopped at byte {i}")
        if not quiet and i % (192 * 500) == 0:
            print(f"\r{i * 100 // len(data)}%", end="", flush=True)
    while True:
        l = line(s)
        if l.startswith("rx ok"):
            if not quiet:
                print(f"\r{l}  ({len(data) / 1024 / max(0.001, time.time() - t0):.0f} KB/s)")
            return
        if l.startswith("rx failed") or not l:
            sys.exit(l or "no final answer")


if __name__ == "__main__":
    args = sys.argv[1:]
    port = None
    if "--port" in args:
        i = args.index("--port")
        port = args[i + 1]
        del args[i:i + 2]
    sys.path.insert(0, os.path.join(root, "tools"))
    import boards
    sfx = ""
    if "--board" in args:
        i = args.index("--board")
        sfx = "_" + args[i + 1]
        del args[i:i + 2]
        if sfx not in boards.FLAGS:
            sys.exit("unknown board: " + sfx[1:] + " (known: " + ", ".join(s[1:] for s in boards.FLAGS if s) + ")")
    src, dst = (args + [None, None])[:2] if args else (boards.card_bin(root, sfx), "/.sys/runtime/quasios-bt.bin")
    if not src or not dst:
        sys.exit("usage: sd_send.py [<file> <path on the microSD>] [--port PORT]")
    s = open_port(port)
    send(s, open(src, "rb").read(), dst)
    if dst.endswith("quasios-bt.bin"):
        p = boards.pending(root, sfx)
        if os.path.exists(p):
            os.remove(p)
