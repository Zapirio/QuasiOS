# PlatformIO post-build check: the REAL firmware.bin must fit its partition.
#
# PlatformIO's "Flash: xx%" leaves out .eh_frame (the unwind tables, ~300 KB
# here), so it says "fits" for an image that does not. esptool then writes the
# image past the end of its partition, over the internal file system, and the
# bootloader refuses it ("doesn't fit in partition"): the board loops. This
# script stops the build (and so the upload) before that can happen.
import csv, os

Import("env")  # noqa: F821


def app_size(env):
    """The size of the partition this firmware goes into (board_build.app_partition_name)."""
    path = os.path.join(env["PROJECT_DIR"], env.GetProjectOption("board_build.partitions"))
    try:
        want = env.GetProjectOption("board_build.app_partition_name")
    except Exception:
        want = ""
    for row in csv.reader(open(path)):
        row = [c.strip() for c in row]
        if len(row) >= 5 and not row[0].startswith("#") and row[1] == "app" and (not want or row[0] == want):
            return int(row[4], 0)
    return 0


def check(source, target, env):
    bin_path = str(target[0])
    size, room = os.path.getsize(bin_path), app_size(env)
    if not room:
        return
    pct = size * 100.0 / room
    print("checksize: firmware.bin %d bytes of %d (%.1f %%), %d KB free" % (size, room, pct, (room - size) // 1024))
    if size > room:
        print("checksize: ERROR the firmware does not fit its partition: NOT uploading it")
        env.Exit(1)


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", check)  # noqa: F821
