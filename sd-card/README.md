# What goes on QuasiPC's microSD

Copy the **contents** of this folder to the root of the card (the `.sys`
folder is hidden on most computers: show hidden files to see it).

| Folder | What | Needed |
|---|---|---|
| `.sys/runtime/quasios-bt.bin` | Blue Radar (QuasiOS-BT: the Bluetooth part) | to open Blue Radar |
| `.sys/logos/*.qlg` | more intro logos (© Zapirio, all rights reserved: `TRADEMARKS.md`) | no |
| `.sys/eink/<bw,bwr,bwy,bwry>/*.qei` | the same logos as still pictures for e-ink screens, one folder per set of inks (© Zapirio, `TRADEMARKS.md`) | only with an e-ink screen |

`quasios-bt.bin` must be the one built together with the QuasiOS on the board
(`pio run -t upload` builds both): any other file is refused. It can also be
installed from the NAS page: Apps > Blue Radar > Install quasios-bt.bin.

Script apps (Pin Tester, the games, `examples/script-apps/*.zip`) are not
copied by hand: install them with the App Installer (NAS page > Apps > Tools)
or over USB with `python3 tools/app_install.py <app.zip>`. Both put them in
`/.sys/apps/<id>/` on the card.
