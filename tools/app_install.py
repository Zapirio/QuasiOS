#!/usr/bin/env python3
# Installs a script app on the board over the USB cable, the way the App Installer
# of the NAS page does (Apps > Tools > App Installer):
#   - the same checks the page makes on the phone: the files at the top of the
#     folder only, their names, app.json and main.lua there, the id, at most 32
#     files, 16 MB each, 32 MB in all;
#   - "appinst begin <id>" on the board: the upload folder /.sys/apps/.inst-<id>
#     on the microSD (no microSD: it refuses, nothing goes to the internal memory);
#   - each file sent there with rx (tools/sd_send.py);
#   - "appinst commit <id>": the board checks every file as /os/apps/put does, then
#     runs the installer's own code: app.json read, old files out (its data/ stays),
#     permissions approved (as when the master taps Install).
# QuasiOS must be running and the serial monitor closed.
#
#   python3 tools/app_install.py examples/script-apps/counter.zip
#   python3 tools/app_install.py examples/script-apps/counter        (the folder)
#   python3 tools/app_install.py a.zip b.zip ... [--port /dev/ttyACM0]
import io, json, os, re, sys, zipfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sd_send import open_port, send, command

NAME = re.compile(r'^[A-Za-z0-9._-]{1,48}$')
ID = re.compile(r'^[a-z0-9][a-z0-9-]{1,23}$')


def files_of(src):
    """[(name, bytes)] of the app, as the page takes them from a .zip or a folder."""
    out = []
    if src.lower().endswith('.zip'):
        with zipfile.ZipFile(src) as z:
            items = [(i.filename, z.read(i)) for i in z.infolist() if not i.is_dir()
                     and not re.search(r'(^|/)(__MACOSX|\.)', i.filename)]
        tops = {n.split('/')[0] if '/' in n else '' for n, _ in items}
        strip = len(next(iter(tops))) + 1 if len(tops) == 1 and '' not in tops else 0   # one folder at the top: its content
        for n, d in items:
            n = n[strip:]
            if n and '/' not in n:
                out.append((n, d))
    else:
        for n in sorted(os.listdir(src)):
            p = os.path.join(src, n)
            if os.path.isfile(p):
                out.append((n, open(p, 'rb').read()))
    return [(n, d) for n, d in out if NAME.match(n) and not n.startswith('.')]


def check(fl):
    names = [n for n, _ in fl]
    if 'app.json' not in names:
        sys.exit('There is no app.json among these files')
    if 'main.lua' not in names:
        sys.exit('There is no main.lua among these files')
    try:
        m = json.loads(dict(fl)['app.json'])
    except ValueError as e:
        sys.exit('app.json is not valid JSON: ' + str(e))
    if not isinstance(m.get('id'), str) or not ID.match(m['id']):
        sys.exit('The id in app.json must be 2-24 lowercase letters, digits and -')
    for k, n in (('name', 24), ('description', 300), ('author', 40), ('version', 12), ('category', 20)):
        v = m.get(k, '')
        if not isinstance(v, str) or len(v) > n or (k == 'name' and not v):
            sys.exit(f'app.json: "{k}" must be text of at most {n} characters')
    if len(fl) > 64 or sum(len(d) for _, d in fl) > 32 << 20 or any(len(d) > 16 << 20 for _, d in fl):
        sys.exit('An app can have at most 64 files, 16 MB each, 32 MB in all')
    return m


def install(s, src):
    fl = files_of(src)
    m = check(fl)
    app = m['id']
    l = command(s, f'appinst begin {app}', 'appinst')
    if not l.startswith('appinst ready'):
        sys.exit(f'{src}: {l}')
    total = sum(len(d) for _, d in fl)
    print(f'{m.get("name", app)} ({app}): {len(fl)} files, {total / 1024:.1f} KB, permissions: {", ".join(m.get("permissions", [])) or "none"}')
    for n, d in fl:
        send(s, d, f'/.sys/apps/.inst-{app}/{n}', quiet=True)
    t, s.timeout = s.timeout, 180              # the board checks every file: a big app takes a while on a C6
    l = command(s, f'appinst commit {app}', 'appinst')
    s.timeout = t
    print('  ' + l)
    if not l.startswith('appinst ok'):
        sys.exit(1)


if __name__ == '__main__':
    args = sys.argv[1:]
    port = None
    if '--port' in args:
        i = args.index('--port')
        port = args[i + 1]
        del args[i:i + 2]
    if not args:
        sys.exit('usage: app_install.py <app.zip or folder> [...] [--port PORT]')
    s = open_port(port)
    for a in args:
        install(s, a)
