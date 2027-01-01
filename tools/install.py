#!/usr/bin/env python3
# The whole of QuasiOS on a board, in one go over the USB cable: the loader and QuasiOS in the
# flash, then the microSD with the system files and every game and app (tools/sd_setup.py).
# Doom is a project of its own (QuasiOS-Doom): it is not installed here.
#
#   ~/.platformio/penv/bin/python tools/install.py                 finds out which board it is
#   ~/.platformio/penv/bin/python tools/install.py --board s3mini  says which one (tools/boards.py)
#   --port /dev/ttyACM0                                            (default: the first found)
# Settings and accounts on the board stay. Stopped half-way: run it again, the files and apps
# already on the card are skipped (sd_setup.py alone does only the card).
import glob, os, re, subprocess, sys, time

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(root, "tools"))
import boards                                   # noqa: E402
import sd_send                                  # noqa: E402


def detect(port):
    """(chip, flash size) as the chip itself says: ('esp32s3', '4MB')."""
    tool = glob.glob(os.path.expanduser("~/.platformio/packages/tool-esptool/esptool"))
    if not tool:
        sys.exit("esptool not found: build once with PlatformIO, or use --board")
    out = subprocess.run([tool[0], "--port", port, "flash-id"], capture_output=True, text=True).stdout
    chip = re.search(r"Chip type:\s+(ESP32(?:-[A-Z]\d+)?)", out)
    size = re.search(r"Detected flash size:\s+(\S+)", out)
    if not chip or not size:
        sys.exit("the board doesn't answer:\n" + out[-600:])
    return chip.group(1).lower().replace("-", ""), size.group(1)


def main():
    args = sys.argv[1:]

    def opt(name):
        if name in args:
            i = args.index(name)
            v = args[i + 1]
            del args[i:i + 2]
            return v
        return None

    port, b = opt("--port"), opt("--board")
    for i in range(120):                        # not there yet (being plugged in, restarting): wait a minute
        if port and os.path.exists(port) or not port and glob.glob("/dev/ttyACM*") + glob.glob("/dev/ttyUSB*"):
            break
        if not i:
            print("waiting for the board on USB...", flush=True)
        time.sleep(0.5)
    port = sd_send.find_port(port)
    chip, size = detect(port)
    if b is None:
        fits = [s for s in boards.FLAGS if boards.CHIPS[s] == chip and boards.FLASH[s] == size]
        if len(fits) != 1:
            sys.exit("this is an %s with %s of flash: say which board it is with --board (%s)" %
                     (chip, size, ", ".join(s[1:] or "c6" for s in fits) or "none of the known ones fits"))
        sfx = fits[0]
    else:
        sfx = "" if b in ("", "c6") else "_" + b
        if sfx not in boards.FLAGS:
            sys.exit("unknown board: %s (known: c6, %s)" % (b, ", ".join(s[1:] for s in boards.FLAGS if s)))
        if (boards.CHIPS[sfx], boards.FLASH[sfx]) != (chip, size):
            sys.exit("the board connected is an %s with %s: not a %s" % (chip, size, b))
    print("board: %s (%s, %s)" % (boards.board_id(root, sfx), chip, size), flush=True)
    for env in ("loader" + sfx, "quasios" + sfx):
        print("flashing %s..." % env, flush=True)
        r = subprocess.run([sys.executable, "-m", "platformio", "run", "-e", env, "-t", "upload", "--upload-port", port],
                           cwd=root, capture_output=True, text=True)
        if r.returncode:
            sys.exit((r.stdout + r.stderr)[-2500:] + "\nflashing failed")
    time.sleep(12)                              # the first start formats the internal memory
    sys.exit(subprocess.run([sys.executable, os.path.join(root, "tools", "sd_setup.py"), "--port", port] +
                            (["--board", sfx[1:]] if sfx else [])).returncode)


if __name__ == "__main__":
    main()
