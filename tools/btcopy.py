# PlatformIO post-build script of the "bt" environment: puts QuasiOS-BT (Blue
# Radar with Bluetooth) where the microSD wants it: sd-card/.sys/runtime/, with the pages of the apps
# that live on the card at its end (tools/sdpages.py).
# Copy that folder to the card, or let the NAS page install it.
import os, sys

Import("env")  # noqa: F821


def copy(source, target, env):
    sys.path.insert(0, os.path.join(env["PROJECT_DIR"], "tools"))
    import sdpages                     # + the pages of the apps that live on the microSD (tools/sdpages.py)
    import boards                      # each board its own file (tools/boards.py)
    root = env["PROJECT_DIR"]
    out = boards.card_bin(root, boards.suffix(env["PIOENV"]))
    _, crc, n = sdpages.attach(root, str(target[0]), out)
    print("btcopy: %s updated (+ the apps' pages, %d bytes)" % (os.path.relpath(out, root), n))


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", copy)  # noqa: F821
