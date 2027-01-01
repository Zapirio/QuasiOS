# Where each board's build files go. The environments of a board share a suffix
# (platformio.ini): quasios / bt / loader for QuasiPC (ESP32-C6, the default board),
# quasios_s3 / bt_s3 / loader_s3 for the Waveshare ESP32-S3-LCD-1.47, quasios_esp32 /
# bt_esp32 / loader_esp32 for the classic ESP32 DevKit, and so on.
#
# QuasiPC keeps the places it always had (sd-card/, release/, src/bt_hash.cpp). Every
# other board gets its own, so building one board never overwrites another's files:
#   QuasiOS-BT for its microSD   .pio/sdcard<sfx>/.sys/runtime/quasios-bt.bin
#   its fingerprint              src/bt_hash<sfx>.cpp
#   the "CHANGED" notice         .pio/quasios-bt<sfx>.pending
#   the update files             release/<board id>/  (python3 tools/release.py publishes
#                                release/ only: see the note in mkupdate.py)
import os, re

PREFIXES = ("quasios", "bt", "loader")
FLAGS = {"": "BOARD_QUASIPC_C6", "_s3": "BOARD_WAVESHARE_S3_LCD147",   # suffix -> board.h block
         "_esp32": "BOARD_ESP32_DEVKIT", "_s3dk": "BOARD_S3_DEVKIT",
         "_s3mini": "BOARD_SPOTPEAR_S3_LCD096"}
CHIPS = {"": "esp32c6", "_s3": "esp32s3", "_esp32": "esp32", "_s3dk": "esp32s3", "_s3mini": "esp32s3"}

FLASH = {"": "4MB", "_s3": "16MB", "_esp32": "4MB", "_s3dk": "16MB", "_s3mini": "4MB"}   # with the chip: tools/install.py tells the boards apart

def suffix(env_name):
    """'quasios_s3' -> '_s3', 'bt' -> ''."""
    for p in PREFIXES:
        if env_name == p or env_name.startswith(p + "_"):
            return env_name[len(p):]
    return ""


def board_id(root, sfx=""):
    """BOARD_ID of the board's block in src/board.h (e.g. quasipc-c6)."""
    text = open(os.path.join(root, "src", "board.h")).read()
    flag = FLAGS.get(sfx, FLAGS[""])
    m = re.search(r"#(?:el)?if defined\(%s\)(.*?)(?:#elif|#else)" % flag, text, re.S)
    m = m and re.search(r'#define\s+BOARD_ID\s+"([^"]+)"', m.group(1))
    return m.group(1) if m else "board"


def board_name(root, sfx=""):
    """BOARD_NAME of the board's block in src/board.h, for people."""
    text = open(os.path.join(root, "src", "board.h")).read()
    m = re.search(r"#(?:el)?if defined\(%s\)(.*?)(?:#elif|#else)" % FLAGS[sfx], text, re.S)
    return re.search(r'BOARD_NAME\s*=\s*"([^"]+)"', m.group(1)).group(1)


def card_bin(root, sfx=""):
    """QuasiOS-BT (+ the apps' pages) for this board's microSD."""
    base = os.path.join(root, "sd-card") if not sfx else os.path.join(root, ".pio", "sdcard" + sfx)
    return os.path.join(base, ".sys", "runtime", "quasios-bt.bin")


def hash_cpp(root, sfx=""):
    return os.path.join(root, "src", "bt_hash%s.cpp" % sfx)


def pending(root, sfx=""):
    return os.path.join(root, ".pio", "quasios-bt%s.pending" % sfx)


def release_dir(root, sfx=""):
    out = os.path.join(root, "release")
    return out if not sfx else os.path.join(out, board_id(root, sfx))
