# PlatformIO post-build script of the "bt" environment: puts QuasiOS-BT (Blue
# Radar with Bluetooth) where the microSD wants it: sd-card/.sys/runtime/.
# Copy that folder to the card, or let the NAS page install it.
import os, shutil

Import("env")  # noqa: F821


def copy(source, target, env):
    out = os.path.join(env["PROJECT_DIR"], "sd-card", ".sys", "runtime")
    os.makedirs(out, exist_ok=True)
    shutil.copyfile(str(target[0]), os.path.join(out, "quasios-bt.bin"))
    print("btcopy: sd-card/.sys/runtime/quasios-bt.bin updated")


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", copy)  # noqa: F821
