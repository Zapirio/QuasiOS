#!/usr/bin/env python3
# Builds QuasiOS for every board (tools/boards.py) with one build time, so that one GitHub release
# can carry them all (tools/release.py) and the web installer has the version of each.
#   ~/.platformio/penv/bin/python tools/build_all.py [s3mini c6 ...]     (default: all; it takes long)
import os, subprocess, sys, time

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(root, "tools"))
import boards                                   # noqa: E402

which = ["" if a == "c6" else "_" + a for a in sys.argv[1:]] or list(boards.FLAGS)
for s in which:
    if s not in boards.FLAGS:
        sys.exit("unknown board: " + s[1:])
# gcc takes __DATE__ and __TIME__ from here (UTC): moved by the time zone, they show the local time
now = int(time.time())
env = dict(os.environ, SOURCE_DATE_EPOCH=str(now + time.localtime(now).tm_gmtoff))
for s in which:
    for what in ("loader", "bt", "quasios"):    # the files with the time in them are compiled again
        d = os.path.join(root, ".pio", "build", what + s, "src")
        for f in os.listdir(d) if os.path.isdir(d) else []:
            if f.startswith("main.cpp"):
                os.remove(os.path.join(d, f))
    for what in ("loader", "quasios"):          # (quasios builds its bt first)
        print("building %s%s..." % (what, s), flush=True)
        if subprocess.run([sys.executable, "-m", "platformio", "run", "-e", what + s], cwd=root, env=env).returncode:
            sys.exit("the build of %s%s failed" % (what, s))
