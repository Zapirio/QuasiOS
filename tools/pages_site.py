# Builds the web installer's site (GitHub Pages, .github/workflows/pages.yml) from the
# files of a release:  python3 tools/pages_site.py <release files> <site> <tag> <release page>
#   site/               web/installer/ (the page and esptool-js)
#   site/fw/            the flash files (from quasios-usb-<board>.zip), quasios-bt.bin,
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

usb = glob.glob(os.path.join(src, "quasios-usb-*.zip"))
if len(usb) != 1:
    sys.exit("pages_site: expected one quasios-usb-<board>.zip in " + src)
board = re.match(r"quasios-usb-(.+)\.zip$", os.path.basename(usb[0])).group(1)
flash = []
with zipfile.ZipFile(usb[0]) as z:
    readme = z.read("README.txt").decode()
    for line in readme.splitlines():                 # "  0x10000  loader.bin": the addresses, from the zip itself
        m = re.match(r"\s+(0x[0-9a-fA-F]+)\s+(\S+\.bin)\s*$", line)
        if m:
            flash.append({"addr": m.group(1), "file": m.group(2)})
            open(os.path.join(fw, m.group(2)), "wb").write(z.read(m.group(2)))
if [f["file"] for f in flash][-1:] != ["quasios.bin"] or len(flash) != 5:
    sys.exit("pages_site: unexpected flash list %r" % flash)
shutil.copyfile(os.path.join(src, "quasios-bt-%s.bin" % board), os.path.join(fw, "quasios-bt.bin"))
logos, sd = [], []
with zipfile.ZipFile(os.path.join(src, "quasios-sdcard-%s.zip" % board)) as z:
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
osbin = open(os.path.join(fw, "quasios.bin"), "rb").read()
m = re.search(rb"\x02QOSFW1\|(\w+)\|([^|]+)\|([^|]+)\|\x03", osbin)   # the firmware's identity card (runtime.h)
if not m:
    sys.exit("pages_site: quasios.bin has no QOSFW1 mark")
rel = {"tag": tag, "page": page, "board": m.group(2).decode(), "build": m.group(3).decode(),
       "flash": flash, "os": "quasios.bin", "bt": "quasios-bt.bin", "logos": logos, "sd": sd, "apps": apps}
json.dump(rel, open(os.path.join(fw, "release.json"), "w"), indent=1)
open(os.path.join(site, ".nojekyll"), "w").close()
print("pages_site: %s, %s, built %s, %d logos, %d other microSD files, %d apps" %
      (tag, rel["board"], rel["build"], len(logos), len(sd), len(apps)))
