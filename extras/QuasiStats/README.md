# QuasiStats

Shows a computer's CPU, RAM, GPU, battery and disks on QuasiPC's screen
(QuasiPC > Apps > **Remote Stats**).

`quasi_stats.py` is also served by the board: Remote Stats page >
**Download quasi_stats.py**. The firmware build packs this file
(tools/gzpages.py -> src/rstat_agent.h): edit it here.

1. QuasiPC: Apps > ESP Server > Turn on, then **Pair a device** (a PIN).
2. Once: `python3 quasi_stats.py --pair my-pc 123456`
3. Then: `python3 quasi_stats.py` (every 3 s, `--every N` to change it).

Linux needs nothing else; Windows and macOS need `pip install psutil`. If
`quasipc.local` is not found: `--host <QuasiPC's address>`. `--once` prints
what it would send.

What it sends: `/dev/stats?t=cpu=12 ram=40 gpu=5 bat=80 disk.SYS=61 every=3`
(docs/DEVICE_API.md). GPU: NVIDIA (`nvidia-smi`) everywhere, AMD on Linux.
Phones and tablets have no script: the Remote Stats page itself sends what the
browser tells (the battery, on Android).
