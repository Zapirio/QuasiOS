# Publishes the last build of QuasiOS as a GitHub release, so the boards find it
# (Apps > Tools > Firmware Update, and once a day by themselves on a Wi-Fi with internet).
#
#   pio run                                   builds; release/ gets the files (tools/mkupdate.py)
#   GITHUB_TOKEN=... python3 tools/release.py [--notes "What's new"] [--draft]
#
# The repository is the one in src/release.h (UPDATE_REPO = "owner/repo"); it must be
# public, the boards ask without an account. The token: github.com > Settings >
# Developer settings > Fine-grained tokens, only that repository, permission
# "Contents: Read and write". It is read from the environment and sent only to
# api.github.com / uploads.github.com; never write it in a file of the project.
# Without a token: on github.com, Releases > Draft a new release, tag = the first
# line of release/TAG, and drop in the files of release/ (all of them).
import json, os, re, sys, urllib.error, urllib.request

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
rel = os.path.join(root, "release")


def die(m):
    sys.exit("release: " + m)


repo = re.search(r'UPDATE_REPO\s*=\s*"([^"]*)"', open(os.path.join(root, "src", "release.h")).read()).group(1)
if not re.fullmatch(r"[\w.-]+/[\w.-]+", repo or ""):
    die('set UPDATE_REPO = "owner/repo" in src/release.h first (then build again: the boards must know it)')
if not os.path.exists(os.path.join(rel, "TAG")):
    die("no build in release/: run  pio run  first")
tag, build = open(os.path.join(rel, "TAG")).read().split("\n")[:2]
files = sorted(f for f in os.listdir(rel) if f.startswith("quasios"))
# The other boards (release/<board id>/): only if built with the same build time, because a board
# looks for its QuasiOS-BT under the tag of its own build. One time for all: tools/build_all.py
for d in sorted(os.listdir(rel)):
    t = os.path.join(rel, d, "TAG")
    if not os.path.exists(t):
        continue
    if open(t).read().split("\n")[0] != tag:
        print("release: %s left out (another build time: tools/build_all.py builds them together)" % d)
        continue
    files += [os.path.join(d, f) for f in sorted(os.listdir(os.path.join(rel, d))) if f.startswith("quasios") and f != "quasios-script-apps.zip"]
token = os.environ.get("GITHUB_TOKEN", "")
args = sys.argv[1:]
notes = args[args.index("--notes") + 1] if "--notes" in args else ""
draft = "--draft" in args
print("release: %s, %s (%s)\n  %s" % (repo, tag, build, "\n  ".join(files)))
if not token:
    die("no GITHUB_TOKEN in the environment (see the top of this file), or publish by hand on github.com")


def call(method, url, body=None, ctype="application/json"):
    data = json.dumps(body).encode() if isinstance(body, dict) else body
    req = urllib.request.Request(url, data=data, method=method, headers={
        "Authorization": "Bearer " + token, "Accept": "application/vnd.github+json",
        "X-GitHub-Api-Version": "2022-11-28", "Content-Type": ctype, "User-Agent": "quasios-release"})
    try:
        with urllib.request.urlopen(req) as r:
            return json.loads(r.read() or b"{}")
    except urllib.error.HTTPError as e:
        die("GitHub answered %d: %s" % (e.code, e.read().decode(errors="replace")[:400]))


body = (notes + "\n\n" if notes else "") + (
    "QuasiOS built %s.\n\n"
    "**Update**: boards on a Wi-Fi with internet find it in Apps > Tools > Firmware Update. "
    "Without internet: download `quasios-update-<board>.zip` here and choose it on that page.\n\n"
    "**First install**: `quasios-usb-<board>.zip` (over USB, esptool or a web flasher) and "
    "`quasios-sdcard-<board>.zip` (the microSD). Example apps and games: `quasios-script-apps.zip`.\n\n"
    "Guide: [docs/INSTALL.md](https://github.com/%s/blob/main/docs/INSTALL.md)" % (build, repo))
r = call("POST", "https://api.github.com/repos/%s/releases" % repo,
         {"tag_name": tag, "name": "QuasiOS " + build, "body": body, "draft": draft, "make_latest": "true"})
up = r["upload_url"].split("{")[0]
for f in files:
    print("release: uploading", f)
    call("POST", up + "?name=" + os.path.basename(f), open(os.path.join(rel, f), "rb").read(), "application/octet-stream")
print("release: done%s: %s" % (" (a draft: publish it on github.com)" if draft else "", r.get("html_url", "")))
