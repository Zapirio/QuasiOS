# Checks the JavaScript of every web page in src/*.h for syntax errors, with
# gjs (GNOME's JavaScript engine). One broken page script stops the whole page
# (buttons and menus vanish), and nothing on the board would tell. Called by
# tools/gzpages.py before each build; skipped when gjs is not installed.
#   python3 tools/jscheck.py      (by hand)
import glob, os, re, shutil, subprocess, sys, tempfile

RX = re.compile(r'static const char (\w+)\[\] PROGMEM = R"(\w*)\((.*?)\)\2";', re.S)


def check(root):
    if not shutil.which("gjs"):
        print("jscheck: gjs not installed, page scripts not checked")
        return []
    errors = []
    with tempfile.TemporaryDirectory() as tmp:
        for fn in sorted(glob.glob(os.path.join(root, "src", "*.h"))):
            for m in RX.finditer(open(fn, encoding="utf-8", errors="replace").read()):
                js = "\n".join(re.findall(r"<script>(.*?)</script>", m.group(3), re.S))
                if not js.strip():
                    continue
                p = os.path.join(tmp, m.group(1) + ".js")
                open(p, "w", encoding="utf-8").write(js)
                code = ("try{new Function(String(new TextDecoder().decode(imports.gi.GLib.file_get_contents(%r)[1])))}"
                        "catch(e){print('ERR '+e.name+': '+e.message+' (line '+e.lineNumber+')')}" % p)
                out = subprocess.run(["gjs", "-c", code], capture_output=True, text=True).stdout.strip()
                if out.startswith("ERR"):
                    errors.append("%s %s: %s" % (os.path.basename(fn), m.group(1), out[4:]))
    for e in errors:
        print("jscheck: " + e)
    if not errors:
        print("jscheck: page scripts OK")
    return errors


if __name__ == "__main__":
    sys.exit(1 if check(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))) else 0)
