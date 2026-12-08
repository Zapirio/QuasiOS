#!/usr/bin/env python3
"""Records the screen of a QuasiPC from another device, with no screen of its own (a
Linux box, a Raspberry Pi...): a video (MP4 or anything ffmpeg writes) or the single frames.

On the board: Apps > Tools > Screen Recorder > "Share screen: on". Then here:

    python3 screen_record.py http://quasipc.local --fps 10 --out video.mp4
    python3 screen_record.py http://192.168.1.50 --seconds 60 --out clip.mp4
    python3 screen_record.py http://quasipc.local --frames shots/    # numbered BMPs, no ffmpeg

Stop with Ctrl+C: the video is closed properly. It needs Python 3 and, for videos, ffmpeg
(sudo apt install ffmpeg). The board sends a frame only when the screen changed; the
script repeats the last one meanwhile, so the video keeps real time.

Copyright 2026 Zapirio. Licensed under the Apache License, Version 2.0.
"""
import argparse
import os
import shutil
import subprocess
import sys
import time
import urllib.error
import urllib.request


def grab(url, ver, timeout):
    """(status, frame bytes or None, version). 204: unchanged."""
    req = urllib.request.Request(f"{url}/os/screen.bmp?v={ver}", headers={"Cache-Control": "no-store"})
    with urllib.request.urlopen(req, timeout=timeout) as r:
        v = r.headers.get("X-Frame", ver)
        return r.status, (r.read() if r.status == 200 else None), v


def main():
    ap = argparse.ArgumentParser(description="Record a QuasiPC's screen (the Screen Recorder's 'Share screen' must be on).")
    ap.add_argument("board", help="the board's address, e.g. http://quasipc.local or http://192.168.1.50")
    ap.add_argument("--fps", type=float, default=10, help="frames a second (default 10; 2-15 make sense)")
    ap.add_argument("--out", default=None, help="the video file (default QuasiPC-<date>.mp4)")
    ap.add_argument("--seconds", type=float, default=0, help="stop after this long (default: until Ctrl+C)")
    ap.add_argument("--zoom", type=int, default=4, help="pixels per screen pixel in the video (default 4, sharp)")
    ap.add_argument("--frames", metavar="FOLDER", help="save numbered BMP frames here instead of a video")
    a = ap.parse_args()

    url = a.board.rstrip("/")
    if "://" not in url:
        url = "http://" + url
    step = 1.0 / max(0.5, min(a.fps, 30))

    ff = None
    if a.frames:
        os.makedirs(a.frames, exist_ok=True)
    else:
        if not shutil.which("ffmpeg"):
            sys.exit("ffmpeg is missing (sudo apt install ffmpeg), or use --frames FOLDER")
        out = a.out or time.strftime("QuasiPC-%Y%m%d-%H%M%S.mp4")
        z = max(1, a.zoom)
        cmd = ["ffmpeg", "-loglevel", "error", "-y", "-f", "image2pipe", "-framerate", f"{a.fps:g}", "-c:v", "bmp", "-i", "-",
               "-vf", f"scale=iw*{z}:ih*{z}:flags=neighbor"]
        if out.lower().endswith((".mp4", ".mkv", ".mov")):
            cmd += ["-c:v", "libx264", "-preset", "veryfast", "-crf", "18", "-pix_fmt", "yuv420p"]
        ff = subprocess.Popen(cmd + [out], stdin=subprocess.PIPE)

    ver, frame, n, fails, t0 = "-1", None, 0, 0, time.monotonic()
    nxt = t0
    print(f"Recording {url} at {a.fps:g} fps" + (f" for {a.seconds:g} s" if a.seconds else "") + ": Ctrl+C to stop", file=sys.stderr)
    try:
        while not a.seconds or time.monotonic() - t0 < a.seconds:
            try:
                st, data, ver = grab(url, ver, max(2.0, step * 4))
                if data:
                    frame = data
                fails = 0
            except urllib.error.HTTPError as e:
                if e.code in (401, 403):
                    sys.exit("The board wants a login: turn on 'Share screen' in its Screen Recorder")
                msg = e.read().decode(errors="replace")[:200]
                print(f"\rboard: {e.code} {msg}", file=sys.stderr)
                fails += 1
            except (urllib.error.URLError, OSError) as e:
                print(f"\rno answer from the board ({e}): trying again", file=sys.stderr)
                fails += 1
            if frame:
                # a frame for every tick that passed (a slow answer doesn't shorten the video)
                now = time.monotonic()
                while nxt <= now:
                    if ff:
                        ff.stdin.write(frame)
                    else:
                        with open(os.path.join(a.frames, f"frame{n:06d}.bmp"), "wb") as f:
                            f.write(frame)
                    n += 1
                    nxt += step
                print(f"\r{n} frames, {now - t0:.0f} s ", end="", file=sys.stderr)
            else:
                nxt = time.monotonic()
            time.sleep(max(0.0, nxt - time.monotonic()) + (2 if fails else 0))
    except KeyboardInterrupt:
        pass
    except BrokenPipeError:
        print("\nffmpeg stopped", file=sys.stderr)
    print(file=sys.stderr)
    if ff:
        try:
            ff.stdin.close()
        except BrokenPipeError:
            pass
        ff.wait()
        print(f"Saved {out} ({n} frames)" if ff.returncode == 0 and n else "No video made", file=sys.stderr)
    else:
        print(f"Saved {n} frames in {a.frames}", file=sys.stderr)


if __name__ == "__main__":
    main()
