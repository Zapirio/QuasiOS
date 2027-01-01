# Builds the web installer's site (GitHub Pages, .github/workflows/pages.yml) from the
# files of a release:  python3 tools/pages_site.py <release files> <site> <tag> <release page>
#   site/               web/installer/ (the page and esptool-js)
#   site/fw/            boards/<board>/: the flash files (from quasios-usb-<board>.zip) and
#                       quasios-bt.bin of every board in the release; for all of them
#                       sd/... every other file of the microSD (quasios-sdcard-<board>.zip:
#                       logos, e-ink pictures, README), apps/<id>/... the files of every game
#                       and app (quasios-script-apps.zip), and release.json listing them all.
#                       The installer puts all of it on the microSD (the apps through the
#                       App Installer: appinst begin / rx / appinst commit).
import glob, io, json, os, re, shutil, sys, zipfile

src, site, tag, page = sys.argv[1:5]
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
shutil.rmtree(site, ignore_errors=True)
shutil.copytree(os.path.join(root, "web", "installer"), site)
fw = os.path.join(site, "fw")
os.makedirs(os.path.join(fw, "logos"))

sys.path.insert(0, os.path.join(root, "tools"))
import boards as known                              # noqa: E402  (tools/boards.py: chip and flash size of each board)

usb = sorted(glob.glob(os.path.join(src, "quasios-usb-*.zip")))
if not usb:
    sys.exit("pages_site: no quasios-usb-<board>.zip in " + src)
MON = "JanFebMarAprMayJunJulAugSepOctNovDec"
boards = []                                         # each board of the release: the page picks the one connected
for u in usb:
    bid = re.match(r"quasios-usb-(.+)\.zip$", os.path.basename(u)).group(1)
    sfx = [s for s in known.FLAGS if known.board_id(root, s) == bid]
    if not sfx:
        sys.exit("pages_site: %s is not in tools/boards.py" % bid)
    out = os.path.join(fw, "boards", bid)
    os.makedirs(out)
    flash = []
    with zipfile.ZipFile(u) as z:
        for line in z.read("README.txt").decode().splitlines():   # "  0x10000  loader.bin": the addresses, from the zip itself
            m = re.match(r"\s+(0x[0-9a-fA-F]+)\s+(\S+\.bin)\s*$", line)
            if m:
                flash.append({"addr": m.group(1), "file": "boards/%s/%s" % (bid, m.group(2))})
                open(os.path.join(out, m.group(2)), "wb").write(z.read(m.group(2)))
    if len(flash) != 5 or not flash[-1]["file"].endswith("/quasios.bin"):
        sys.exit("pages_site: unexpected flash list %r" % flash)
    shutil.copyfile(os.path.join(src, "quasios-bt-%s.bin" % bid), os.path.join(out, "quasios-bt.bin"))
    m = re.search(rb"\x02QOSFW1\|(\w+)\|([^|]+)\|([^|]+)\|\x03", open(os.path.join(out, "quasios.bin"), "rb").read())
    if not m or m.group(2).decode() != bid:         # the firmware's identity card (runtime.h)
        sys.exit("pages_site: the quasios.bin of %s is not that board's" % bid)
    d = re.match(r"(\w{3})\s+(\d+)\s+(\d{4})\s+(\d+):(\d+):(\d+)", m.group(3).decode())
    btag = "b%s%02d%02d-%02d%02d%02d" % (d.group(3), MON.index(d.group(1)) // 3 + 1, int(d.group(2)), int(d.group(4)), int(d.group(5)), int(d.group(6)))
    boards.append({"id": bid, "name": known.board_name(root, sfx[0]), "chip": known.CHIPS[sfx[0]], "flashSize": known.FLASH[sfx[0]],
                   "build": m.group(3).decode(), "tag": btag, "flash": flash,
                   "os": "boards/%s/quasios.bin" % bid, "bt": "boards/%s/quasios-bt.bin" % bid})
logos, sd = [], []
with zipfile.ZipFile(os.path.join(src, "quasios-sdcard-%s.zip" % boards[0]["id"])) as z:
    for n in sorted(z.namelist()):
        if n.endswith("/") or n == ".sys/runtime/quasios-bt.bin":
            continue
        if n.startswith(".sys/logos/") and n.endswith(".qlg"):
            open(os.path.join(fw, "logos", os.path.basename(n)), "wb").write(z.read(n))
            logos.append("logos/" + os.path.basename(n))
            continue
        p = os.path.join(fw, "sd", n)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        open(p, "wb").write(z.read(n))
        sd.append(n)
NAME = re.compile(r"^[A-Za-z0-9._-]{1,48}$")
apps = []                                           # each app's files, as the App Installer takes them
with zipfile.ZipFile(os.path.join(src, "quasios-script-apps.zip")) as outer:
    for an in sorted(outer.namelist()):
        if not an.endswith(".zip"):
            continue
        with zipfile.ZipFile(io.BytesIO(outer.read(an))) as z:
            items = [(i.filename, z.read(i)) for i in z.infolist() if not i.is_dir()
                     and not re.search(r"(^|/)(__MACOSX|\.)", i.filename)]
        tops = {n.split("/")[0] if "/" in n else "" for n, _ in items}
        cut = len(next(iter(tops))) + 1 if len(tops) == 1 and "" not in tops else 0
        fl = [(n[cut:], d) for n, d in items if n[cut:] and "/" not in n[cut:] and NAME.match(n[cut:])]
        m = json.loads(dict(fl)["app.json"])
        for n, d in fl:
            p = os.path.join(fw, "apps", m["id"], n)
            os.makedirs(os.path.dirname(p), exist_ok=True)
            open(p, "wb").write(d)
        apps.append({"id": m["id"], "name": m.get("name", m["id"]), "files": [n for n, _ in fl]})
rel = {"tag": tag, "page": page, "boards": boards, "logos": logos, "sd": sd, "apps": apps}
json.dump(rel, open(os.path.join(fw, "release.json"), "w"), indent=1)
open(os.path.join(site, ".nojekyll"), "w").close()
print("pages_site: %s, %s, %d logos, %d other microSD files, %d apps" %
      (tag, ", ".join("%s (%s)" % (x["id"], x["tag"]) for x in boards), len(logos), len(sd), len(apps)))
