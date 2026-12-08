// Image Compressor, the page. Everything heavy runs here, on the device that opened it:
// decoding (the browser), encoding (enc.js: WebAssembly, in Workers when possible).
// The board only hands over the files (qa.fs) and keeps the settings (main.lua).
'use strict';
const $ = id => document.getElementById(id);
const BASE = new URL('f/', location.href).href;
const IMG = /\.(jpe?g|png|webp)$/i;
const LEVELS = { hi: [82, 'No difference you can see: the safe choice for photos you keep.'],
                 mid: [74, 'Much smaller; a difference only when zooming in a lot.'],
                 lo: [62, 'The smallest: fine for sharing and the web.'] };
let S = { lvl: 'mid', q: 74, fmt: 'same', png: 'lossless', size: '0', exif: 'all', out: 'folder', src: 'sd', dir: '/', dest: '/Compressed', sub: false, to: 'dev' };
// to: where the small copies go: 'dev' this phone / PC (Downloads, or a folder picked), 'board' the QuasiPC
const toDev = () => S.to !== 'board';
let FOLDER = '';                         // the folder of this device picked for this visit ('' : Downloads)
let pool = null, MAXMP = 50, ORIENTS = true, running = false, stopNow = false, armed = false;
// DECODE: the workers decode the pictures themselves (W_ORIENTS: and turn them by their EXIF).
// BUDGET: the megapixels being worked on at once; RECYCLE: a worker that did a picture this big
// is closed and a new one started (its memory only goes back to the device that way).
let DECODE = false, W_ORIENTS = true, BUDGET = 50, RECYCLE = 30, PHONE = false;
const sel = new Map();                   // the chosen pictures on the QuasiPC: path -> size

const kb = n => n < 1024 * 1024 ? Math.max(1, Math.round(n / 1024)) + ' KB' : (n / 1048576).toFixed(n < 10485760 ? 2 : 1) + ' MB';
const sec = ms => ms < 1000 ? '<1 sec' : ms < 60000 ? Math.round(ms / 1000) + ' sec' : Math.round(ms / 60000) + ' min';
const extOf = n => (n.match(/\.([^./]+)$/) || [, ''])[1].toLowerCase();
const join = (d, n) => (d === '/' ? '' : d) + '/' + n;
const dirOf = p => p.slice(0, p.lastIndexOf('/')) || '/';
const nameOf = p => p.slice(p.lastIndexOf('/') + 1);

// ---------------------------------------------------------------- the encoders: Workers, or this page
function makePool(n) {
  const src = `let E;onmessage=async e=>{const m=e.data;try{E||=await import(m.base+'enc.js');
const r=m.bench?await E.bench():m.probe?await E.probe(m.probe):m.image?await E.encodeImage(m.image):await E.encode(m.job);
const b=r instanceof Uint8Array?r:r&&r.out instanceof Uint8Array?r.out:null;
postMessage({id:m.id,out:r},b?[b.buffer]:[])}
catch(x){postMessage({id:m.id,err:String(x&&x.message||x)})}}`;
  const url = URL.createObjectURL(new Blob([src], { type: 'text/javascript' }));
  const ws = [], wait = new Map();
  let id = 0;
  const spawn = i => {
    const w = new Worker(url);                  // classic (it imports enc.js itself): module Workers made from a blob don't start in the app's sandbox
    w.busy = false;
    w.onmessage = e => { const p = wait.get(e.data.id); if (!p) return; wait.delete(e.data.id);
      if (p.recycle) { w.terminate(); ws[i] = spawn(i); } else w.busy = false;   // a big one: its memory back to the device
      next();
      e.data.err !== undefined ? p.no(new Error(e.data.err)) : p.ok(e.data.out) };
    w.onerror = e => {                   // it crashed (out of memory?): a new one takes its place
      e.preventDefault && e.preventDefault();
      for (const [k, p] of wait) if (p.w === w) { wait.delete(k); p.no(new Error('out of memory on this device: try a smaller size')); }
      w.terminate(); ws[i] = spawn(i); next();
    };
    return w;
  };
  for (let i = 0; i < n; i++) ws.push(spawn(i));
  const q = [];
  function next() {
    while (q.length) {
      const w = ws.find(w => !w.busy); if (!w) return;
      const t = q.shift(); w.busy = true; t.w = w; wait.set(t.msg.id, t);
      w.postMessage(t.msg, t.tr || []);
    }
  }
  return { n, run(msg, tr, recycle) { return new Promise((ok, no) => { msg.id = ++id; msg.base = BASE; q.push({ msg, tr, ok, no, recycle }); next(); }); },
           end() { ws.forEach(w => w.terminate()); } };
}
function inPage() {                      // no Workers: the same code on this page (one at a time)
  let E, chain = Promise.resolve();
  return { n: 1, run(msg) {
    const r = chain.then(async () => { E ||= await import(BASE + 'enc.js'); await new Promise(r => setTimeout(r, 20));
      return msg.bench ? E.bench() : msg.probe ? E.probe(msg.probe) : msg.image ? E.encodeImage(msg.image) : E.encode(msg.job); });
    chain = r.catch(() => {}); return r; }, end() {} };
}
const timeout = (p, ms, why) => Promise.race([p, new Promise((_, no) => setTimeout(() => no(new Error(why)), ms))]);

// ---------------------------------------------------------------- is this device up to it?
function verdict(icon, title, sub, cls) {
  $('ckI').textContent = icon; $('ckT').textContent = title; $('ckS').textContent = sub;
  $('chk').classList.remove('bad', 'warn'); if (cls) $('chk').classList.add(cls);
  if (cls === 'bad') tell({ k: 'no' });   // the board: USE ANOTHER DEVICE
}
async function turnedJpeg() {            // a 2 x 1 JPEG whose EXIF says "turned 90°"
  const c = document.createElement('canvas'); c.width = 2; c.height = 1;
  const b = new Uint8Array(await (await new Promise(r => c.toBlob(r, 'image/jpeg'))).arrayBuffer());
  const exif = [0xFF, 0xE1, 0, 34, 0x45, 0x78, 0x69, 0x66, 0, 0, 0x4D, 0x4D, 0, 0x2A, 0, 0, 0, 8, 0, 1,
                0x01, 0x12, 0, 3, 0, 0, 0, 1, 0, 6, 0, 0, 0, 0, 0, 0];
  const j = new Uint8Array(b.length + exif.length); j.set(b.subarray(0, 2)); j.set(exif, 2); j.set(b.subarray(2), 2 + exif.length);
  return j;
}
async function orientTest() {            // does the browser turn photos by their EXIF orientation?
  try {
    const bm = await bitmap(new Blob([await turnedJpeg()]), false);
    const turned = bm.width === 1; bm.close && bm.close(); return turned;
  } catch (e) { return true; }
}
async function check() {
  const need = [['WebAssembly', typeof WebAssembly == 'object'], ['createImageBitmap', typeof createImageBitmap == 'function'],
                ['Blob', typeof Blob == 'function'], ['fetch', typeof fetch == 'function']];
  const miss = need.filter(x => !x[1]).map(x => x[0]);
  if (miss.length) return verdict('⛔', 'This browser can\'t do it', 'It lacks ' + miss.join(', ') + '. Open the QuasiPC from a recent Chrome, Firefox, Edge or Safari.', 'bad');
  const cores = navigator.hardwareConcurrency || 2, mem = navigator.deviceMemory || 0;
  let n = Math.max(1, Math.min(4, cores - 1));
  if (mem && mem <= 2) n = 1; else if (mem && mem <= 4) n = Math.min(n, 2);
  MAXMP = mem && mem <= 2 ? 16 : mem && mem <= 4 ? 30 : 50;
  PHONE = /Android|iPhone|iPad|Mobile/.test(navigator.userAgent);
  if (PHONE) { n = Math.min(n, 2); MAXMP = Math.min(MAXMP, 24); }   // a phone: its browser gets a small share of the memory
  // at once at most one big picture on a phone (or two of 12 MP); a PC with memory takes more
  BUDGET = PHONE || (mem && mem <= 4) ? MAXMP : Math.max(MAXMP, (mem || 8) * 8);
  RECYCLE = PHONE ? 6 : 30;
  if (!mem && /Safari/.test(navigator.userAgent) && !/Chrome|Chromium|Android/.test(navigator.userAgent)) MAXMP = 16;  // Safari's canvas limit
  let ms = 0, how = 'workers';
  try {
    pool = makePool(n);
    ms = await timeout(pool.run({ bench: 1 }), 60000, 'slow');
  } catch (e) {
    if (pool) pool.end();
    if (e.message === 'slow') { pool = null; return verdict('🥔', 'This device is too slow', 'The speed test took over a minute: a 12 MP photo would take many minutes. Use a newer phone or a PC.', 'bad'); }
    how = 'page'; n = 1; pool = inPage();
    try { ms = await timeout(pool.run({ bench: 1 }), 60000, 'slow'); }
    catch (e2) {
      pool = null;
      return verdict(e2.message === 'slow' ? '🥔' : '⛔', e2.message === 'slow' ? 'This device is too slow' : 'The encoders don\'t start here',
        e2.message === 'slow' ? 'The speed test took over a minute.' : 'This browser couldn\'t load them (' + e2.message + '). Try a recent Chrome, Firefox, Edge or Safari.', 'bad');
    }
  }
  ORIENTS = await orientTest();
  try {                                  // can the workers decode too? (then the page holds no pixels)
    const pr = await timeout(pool.run({ probe: await turnedJpeg() }), 20000, 'slow');
    DECODE = !!pr.ok; W_ORIENTS = !!pr.turns;
  } catch (e) { DECODE = false; }
  const per12 = ms * 12e6 / (1024 * 768);              // one 12 MP photo on one core
  const per = per12 / pool.n;                           // ... with all the workers going
  const detail = `About ${sec(per12)} for a 12 MP photo, ${pool.n} at a time` + (how === 'page' ? ' (no workers: the page may stutter)' : '') +
    `. ${cores} cores${mem ? ', ' + mem + ' GB' : ''}. Pictures over ${MAXMP} MP are made smaller to fit.`;
  if (per12 > 90000) {
    verdict('🥔', 'This device is too slow', `About ${sec(per12)} for each 12 MP photo. Use a newer phone or a PC, or try anyway with small pictures.`, 'bad');
    $('ckB').classList.remove('hide');
    $('anyway').onclick = () => { $('ckB').classList.add('hide'); ready(); };
    return;
  }
  if (per12 > 25000) verdict('🐢', 'It works, but slowly', detail + ' A smaller size helps.', 'warn');
  else verdict(per12 > 8000 ? '👍' : '🚀', per12 > 8000 ? 'This device will do' : 'This device is fast', detail);
  ready();
}

// ---------------------------------------------------------------- settings
function showSettings() {
  document.querySelectorAll('#lvl button').forEach(b => b.classList.toggle('on', b.dataset.v === S.lvl));
  $('qBox').classList.toggle('hide', S.lvl !== 'own');
  $('q').value = S.q; $('qv').textContent = S.q;
  $('lvlN').textContent = S.lvl === 'own' ? 'Quality ' + S.q + ': 80-85 looks like the original, under 60 shows.' : LEVELS[S.lvl][1];
  for (const k of ['fmt', 'png', 'size', 'exif', 'out']) $(k).value = S[k];
  $('dest').value = S.dest; $('sub').checked = !!S.sub; $('toB').checked = !toDev();
  document.querySelectorAll('#srcT button').forEach(b => b.classList.toggle('on', b.dataset.v === S.src));
  $('sd').classList.toggle('hide', S.src !== 'sd'); $('dev').classList.toggle('hide', S.src !== 'dev');
  $('toD').classList.toggle('hide', !toDev()); $('toQ').classList.toggle('hide', toDev());
  $('destF').classList.toggle('hide', S.src !== 'dev' || toDev()); $('outF').classList.toggle('hide', S.src !== 'sd' || toDev());
  $('outW').classList.toggle('hide', S.src !== 'sd' || S.out !== 'replace' || toDev());
  $('toWhere').textContent = FOLDER ? '📁 ' + FOLDER : '⬇️ Downloads';
  $('toPick').classList.toggle('hide', !qa.canPickFolder); $('toBack').classList.toggle('hide', !FOLDER);
  $('toHelp').classList.toggle('hide', !!qa.canPickFolder);
  summary();
  count();
}
// The settings stay folded away: their title says what is chosen (in red when the originals go).
function summary() {
  const t = [S.lvl === 'own' ? 'Quality ' + S.q : { hi: 'High quality', mid: 'Balanced', lo: 'Smallest' }[S.lvl]];
  if (S.fmt !== 'same') t.push(S.fmt === 'webp' ? 'WebP' : 'JPEG');
  if (S.size !== '0') t.push('≤ ' + S.size + ' px');
  if (S.exif !== 'all') t.push(S.exif === 'none' ? 'no EXIF' : 'no place');
  if (S.png !== 'lossless') t.push('PNG 256 colours');
  if (!toDev()) t.push('saved on the QuasiPC');
  const rep = S.src === 'sd' && S.out === 'replace' && !toDev();
  if (rep) t.push('replaces the originals');
  $('howS').textContent = t.join(' · ');
  $('howS').classList.toggle('red', rep);
}
let saveT;
function saved() { showSettings(); clearTimeout(saveT); saveT = setTimeout(() => qa.post('/set', S).catch(() => {}), 600); }
document.querySelectorAll('#lvl button').forEach(b => b.onclick = () => { S.lvl = b.dataset.v; if (LEVELS[S.lvl]) S.q = LEVELS[S.lvl][0]; saved(); });
$('q').oninput = () => { S.q = +$('q').value; saved(); };
for (const k of ['fmt', 'png', 'size', 'exif']) $(k).onchange = () => { S[k] = $(k).value; saved(); };
$('out').onchange = () => { S.out = $('out').value; saved(); };
$('dest').onchange = () => { S.dest = $('dest').value.trim() || '/Compressed'; saved(); };
$('sub').onchange = () => { S.sub = $('sub').checked; saved(); };
$('toB').onchange = () => { S.to = $('toB').checked ? 'board' : 'dev'; fresh(); saved(); };
$('toPick').onclick = async () => { try { const n = await qa.pickFolder(); if (n) { FOLDER = n; showSettings(); } } catch (e) { if (e.message) qa.toast(e.message, true); } };
$('toBack').onclick = async () => { try { await qa.pickFolder(null); } catch (e) {} FOLDER = ''; showSettings(); };
document.querySelectorAll('#srcT button').forEach(b => b.onclick = () => { if (running) return; fresh(); S.src = b.dataset.v; saved(); });
function fresh() { if (!running) { $('run').classList.add('hide'); failed = []; } }   // a new choice: the last results go away
$('pick').onchange = () => { fresh(); count(); };
// Android 13+: when the input takes only pictures, Chrome opens the system Photo Picker, which hands
// over a copy whose announced size can differ from its bytes (it takes the location out of camera
// photos): Chrome then refuses every read ("NotReadableError"), the big photos above all. One type
// that isn't a picture makes Android open its Files chooser instead, which gives the real file.
if (/Android/i.test(navigator.userAgent)) { $('pick').accept += ',application/x-quasi-picture'; $('pickHelp').classList.remove('hide'); }

// ---------------------------------------------------------------- the folders on the QuasiPC
let entries = [];
async function list(d) {
  try { entries = await qa.fs.list(d); }
  catch (e) { qa.toast(e.message, true); if (d !== '/') return list('/'); entries = []; }
  S.dir = d; saved();
  entries = entries.filter(e => e.d || IMG.test(e.n));
  entries.sort((a, b) => b.d - a.d || a.n.localeCompare(b.n, undefined, { numeric: true, sensitivity: 'base' }));
  draw();
}
function draw() {
  $('path').textContent = S.dir; $('up').disabled = S.dir === '/';
  const ls = $('ls'); ls.textContent = '';
  if (!entries.length) { ls.innerHTML = '<div class="empty">No pictures or folders here</div>'; return; }
  for (const e of entries) {
    const r = document.createElement('div'), p = join(S.dir, e.n);
    r.className = 'row' + (e.d ? ' dir' : '');
    if (e.d) { r.innerHTML = '<span>📁</span><span class="n"></span>'; r.onclick = () => list(p); }
    else {
      r.innerHTML = '<input type="checkbox"><span class="n"></span><span class="s"></span>';
      const c = r.firstChild; c.checked = sel.has(p);
      r.querySelector('.s').textContent = kb(e.s);
      r.onclick = ev => { if (ev.target !== c) c.checked = !c.checked; c.checked ? sel.set(p, e.s) : sel.delete(p); fresh(); count(); };
    }
    r.querySelector('.n').textContent = e.n;
    ls.appendChild(r);
  }
}
async function walk(d, depth, out) {     // every picture under d (not inside the "compressed" folders)
  if (out.size > 5000) return;
  let es; try { es = await qa.fs.list(d); } catch (e) { return; }
  for (const e of es) {
    const p = join(d, e.n);
    if (e.d) { if (depth < 8 && e.n.toLowerCase() !== 'compressed') await walk(p, depth + 1, out); }
    else if (IMG.test(e.n)) out.set(p, e.s);
  }
}
$('up').onclick = () => list(dirOf(S.dir));
$('none').onclick = () => { sel.clear(); fresh(); draw(); count(); };
$('all').onclick = async () => {
  fresh();
  if (S.sub) { $('all').disabled = true; $('all').textContent = 'Looking…'; await walk(S.dir, 0, sel); $('all').disabled = false; $('all').textContent = 'Select all'; }
  else for (const e of entries) if (!e.d) sel.set(join(S.dir, e.n), e.s);
  draw(); count();
};
function items() {
  if (S.src === 'sd') return [...sel].map(([path, size]) => ({ path, size, name: nameOf(path) }));
  return [...$('pick').files].filter(f => IMG.test(f.name) || /^image\/(jpeg|png|webp)$/.test(f.type)).map(f => ({ file: f, size: f.size, name: f.name }));
}
// The board's screen follows: the pictures chosen, then each one done (main.lua "/show").
// One message at a time, in order; one waiting of each kind at most (the latest) when the board
// is slower than the batch.
let tellQ = [], telling = false, readyKey = '';
async function tell(a) {
  tellQ = tellQ.filter(m => m.k !== a.k); tellQ.push(a);
  if (telling) return;
  telling = true;
  while (tellQ.length) { try { await qa.post('/show', '', tellQ.shift()); } catch (e) {} }
  telling = false;
}
function count() {
  if (running) return;
  const it = items(), tot = it.reduce((a, b) => a + b.size, 0);
  const key = it.length + '/' + tot; if (key !== readyKey) { readyKey = key; tell({ k: 'ready', n: it.length, kb: Math.round(tot / 1024) }); }
  $('go').disabled = !it.length || !pool;
  $('go').textContent = it.length ? `Compress ${it.length} picture${it.length > 1 ? 's' : ''} (${kb(tot)})` : 'Choose some pictures';
}

// ---------------------------------------------------------------- reading a picture
function kindOf(b) {
  if (b[0] === 0xFF && b[1] === 0xD8) return 'jpeg';
  if (b[0] === 0x89 && b[1] === 0x50 && b[2] === 0x4E && b[3] === 0x47) return 'png';
  if (b[0] === 0x52 && b[1] === 0x49 && b[8] === 0x57 && b[9] === 0x45 && b[10] === 0x42 && b[11] === 0x50) return 'webp';
  return null;
}
function animated(b, kind) {             // APNG / animated WebP: left alone (one frame would be lost)
  const s = String.fromCharCode.apply(null, b.subarray(0, Math.min(b.length, 4096)));
  return kind === 'png' ? s.includes('acTL') && s.indexOf('acTL') < s.indexOf('IDAT') : kind === 'webp' && s.includes('ANIM');
}
function pngSize(b) { const v = new DataView(b.buffer, b.byteOffset); return [v.getUint32(16), v.getUint32(20)]; }
function webpSize(b) {
  const t = String.fromCharCode(b[12], b[13], b[14], b[15]);
  if (t === 'VP8X') return [1 + (b[24] | b[25] << 8 | b[26] << 16), 1 + (b[27] | b[28] << 8 | b[29] << 16)];
  if (t === 'VP8 ') return [(b[26] | b[27] << 8) & 0x3fff, (b[28] | b[29] << 8) & 0x3fff];
  if (t === 'VP8L') { const v = b[21] | b[22] << 8 | b[23] << 16 | b[24] << 24; return [1 + (v & 0x3fff), 1 + (v >> 14 & 0x3fff)]; }
  return [0, 0];
}
// The megapixels that will be worked on (after "Size" and the device's limit), from the file's header.
function mpOf(b, kind, info, max) {
  const [w, h] = kind === 'jpeg' ? [info.w, info.h] : kind === 'png' ? pngSize(b) : webpSize(b);
  if (!w || !h) return MAXMP / 2;
  const k = max && Math.max(w, h) > max ? max / Math.max(w, h) : 1;
  return Math.min(MAXMP, w * h * k * k / 1e6);
}
// The megapixels at work, all lanes together: a picture waits while others hold too much.
let memUsed = 0, memWait = [];
async function take(mp) {
  while (memUsed > 0 && memUsed + mp > BUDGET) await new Promise(r => memWait.push(r));
  memUsed += mp;
}
function give(mp) { memUsed = Math.max(0, memUsed - mp); memWait.splice(0).forEach(r => r()); }
// The board answers one request at a time: the pictures go to and from it one after the other
// (asked together, the last ones waited behind the others until they gave up).
// Saving goes first: a result waiting for its turn holds memory, and it is quick.
const boardQ = [];
let boardBusy = false;
function onBoard(fn, first) {
  return new Promise((ok, no) => { boardQ[first ? 'unshift' : 'push']({ fn, ok, no }); boardNext(); });
}
async function boardNext() {
  if (boardBusy || !boardQ.length) return;
  boardBusy = true;
  const t = boardQ.shift();
  try { t.ok(await t.fn()); } catch (e) { t.no(e); }
  boardBusy = false; boardNext();
}
const put = (p, data, over) => onBoard(() => qa.fs.put(p, data, over), true);
function segments(b) {                   // a JPEG's markers up to the picture data
  const out = []; let i = 2;
  while (i + 4 <= b.length && b[i] === 0xFF) {
    const m = b[i + 1];
    if (m === 0xFF) { i++; continue; }
    if (m === 0xDA || m === 0xD9) break;
    const len = b[i + 2] << 8 | b[i + 3];
    out.push({ m, s: i, e: i + 2 + len });
    i += 2 + len;
  }
  return out;
}
const isStr = (b, at, s) => { for (let k = 0; k < s.length; k++) if (b[at + k] !== s.charCodeAt(k)) return false; return true; };
function jpegInfo(b) {
  const info = { exif: null, xmp: null, icc: [], w: 0, h: 0, orient: 1 };
  for (const g of segments(b)) {
    if (g.m === 0xE1 && isStr(b, g.s + 4, 'Exif\0\0') && !info.exif) info.exif = b.slice(g.s, g.e);
    else if (g.m === 0xE1 && isStr(b, g.s + 4, 'http://ns.adobe.com/xap/1.0/')) info.xmp = b.slice(g.s, g.e);
    else if (g.m === 0xE2 && isStr(b, g.s + 4, 'ICC_PROFILE')) info.icc.push(b.slice(g.s, g.e));
    else if (g.m >= 0xC0 && g.m <= 0xCF && g.m !== 0xC4 && g.m !== 0xC8 && g.m !== 0xCC) { info.h = b[g.s + 5] << 8 | b[g.s + 6]; info.w = b[g.s + 7] << 8 | b[g.s + 8]; }
  }
  if (info.exif) try { info.orient = exif(info.exif, {}).orient; } catch (e) { info.exif = null; }
  return info;
}
// Reads (and, with o, changes) an EXIF segment: o.orient1 sets the orientation to "upright",
// o.w/o.h the stored size, o.noGps empties the place, o.noThumb drops the small preview.
function exif(seg, o) {
  const T = 10, v = new DataView(seg.buffer, seg.byteOffset + T, seg.length - T), le = seg[T] === 0x49, L = v.byteLength;
  const u16 = a => v.getUint16(a, le), u32 = a => v.getUint32(a, le);
  const SZ = [0, 1, 1, 2, 4, 8, 1, 1, 2, 4, 8, 4, 8];
  let orient = 1, maxEnd = 8;
  const ifd = (at, sub) => {
    if (at < 8 || at + 2 > L) return 0;
    const n = u16(at); if (at + 2 + n * 12 + 4 > L) return 0;
    maxEnd = Math.max(maxEnd, at + 2 + n * 12 + 4);
    for (let k = 0; k < n; k++) {
      const e = at + 2 + k * 12, tag = u16(e), type = u16(e + 2), cnt = u32(e + 4), size = (SZ[type] || 1) * cnt;
      if (size > 4) { const off = u32(e + 8); if (off + size <= L) maxEnd = Math.max(maxEnd, off + size); }
      if (tag === 0x0112 && type === 3) { orient = u16(e + 8); if (o.orient1) v.setUint16(e + 8, 1, le); }
      else if ((tag === 0xA002 || tag === 0xA003) && sub === 'exif' && o.w) {
        const val = tag === 0xA002 ? o.w : o.h;
        if (type === 3) v.setUint16(e + 8, Math.min(val, 65535), le); else if (type === 4) v.setUint32(e + 8, val, le);
      }
      else if (tag === 0x8769) ifd(u32(e + 8), 'exif');
      else if (tag === 0xA005) ifd(u32(e + 8), 'interop');
      else if (tag === 0x8825) {
        const g = u32(e + 8);
        if (o.noGps && g >= 8 && g + 2 <= L) {          // the place: wiped, not only hidden
          const gn = u16(g);
          for (let i = 0; i < gn && g + 2 + i * 12 + 12 <= L; i++) {
            const ge = g + 2 + i * 12, gs = (SZ[u16(ge + 2)] || 1) * u32(ge + 4);
            if (gs > 4) { const off = u32(ge + 8); if (off + gs <= L) for (let z = 0; z < gs; z++) v.setUint8(off + z, 0); }
            for (let z = 0; z < 12; z++) v.setUint8(ge + z, 0);
          }
          v.setUint16(g, 0, le);
        } else ifd(g, 'gps');
      }
    }
    return u32(at + 2 + n * 12);
  };
  const ifd0 = u32(4), next = ifd(ifd0, 'ifd0');
  let out = seg;
  if (o.noThumb && next) {               // the preview isn't turned with the picture: dropped
    v.setUint32(ifd0 + 2 + u16(ifd0) * 12, 0, le);
    if (next >= maxEnd) {                // it's at the end (as usual): cut it off
      out = seg.slice(0, T + next);
      out[2] = (out.length - 2) >> 8; out[3] = (out.length - 2) & 255;
    }
  }
  return { orient, seg: out };
}
async function bitmap(blob, raw) {
  const o = { imageOrientation: 'from-image' };
  if (raw) o.colorSpaceConversion = 'none';
  try { return await createImageBitmap(blob, o); } catch (e) {}
  try { return await createImageBitmap(blob); } catch (e) {}
  return await new Promise((ok, no) => {   // older browsers: an <img>
    const u = URL.createObjectURL(blob), im = new Image();
    im.onload = () => { URL.revokeObjectURL(u); ok(im); }; im.onerror = () => { URL.revokeObjectURL(u); no(new Error('the browser can\'t read it')); };
    im.src = u;
  });
}
// The pixels, upright and at the chosen size. orient: the EXIF orientation the browser didn't apply.
function pixels(img, orient, max, white) {
  let w = img.width, h = img.height;
  const swap = orient >= 5; if (swap) [w, h] = [h, w];
  let k = max && Math.max(w, h) > max ? max / Math.max(w, h) : 1;
  if (w * h * k * k > MAXMP * 1e6) k = Math.sqrt(MAXMP * 1e6 / (w * h));   // more than this device can hold: smaller
  const cw = Math.max(1, Math.round(w * k)), ch = Math.max(1, Math.round(h * k));
  const c = typeof OffscreenCanvas == 'function' ? new OffscreenCanvas(cw, ch) : Object.assign(document.createElement('canvas'), { width: cw, height: ch });
  const x = c.getContext('2d', { willReadFrequently: true });
  x.imageSmoothingEnabled = true; x.imageSmoothingQuality = 'high';
  const M = { 2: [-1, 0, 0, 1, cw, 0], 3: [-1, 0, 0, -1, cw, ch], 4: [1, 0, 0, -1, 0, ch], 5: [0, 1, 1, 0, 0, 0],
              6: [0, 1, -1, 0, cw, 0], 7: [0, -1, -1, 0, cw, ch], 8: [0, -1, 1, 0, 0, ch] }[orient];
  if (white) { x.fillStyle = '#fff'; x.fillRect(0, 0, cw, ch); }   // JPEG has no transparency: white, not black
  if (M) x.setTransform(...M);
  x.drawImage(img, 0, 0, swap ? ch : cw, swap ? cw : ch);
  const d = x.getImageData(0, 0, cw, ch);
  c.width = c.height = 1;
  return { w: cw, h: ch, px: d.data.buffer };
}
function withMeta(out, info, w, h) {     // the original's colour profile and (by the setting) EXIF into the new JPEG
  const add = [];
  if (info.exif && S.exif !== 'none') add.push(exif(info.exif.slice(), { orient1: true, w, h, noGps: S.exif === 'nogps', noThumb: true }).seg);
  if (info.xmp && S.exif === 'all') {
    const x = info.xmp.slice(), s = new TextDecoder('latin1').decode(x);
    for (const r of [/tiff:Orientation="(\d)"/, /<tiff:Orientation>(\d)</]) { const m = r.exec(s); if (m) x[m.index + m[0].indexOf(m[1])] = 0x31; }
    add.push(x);
  }
  add.push(...info.icc);
  if (!add.length) return out;
  let p = 2; if (out[2] === 0xFF && out[3] === 0xE0) p = 4 + (out[4] << 8 | out[5]);   // after JFIF
  const len = add.reduce((a, b) => a + b.length, 0), r = new Uint8Array(out.length + len);
  r.set(out.subarray(0, p)); let at = p; for (const a of add) { r.set(a, at); at += a.length; } r.set(out.subarray(p), at);
  return r;
}

// ---------------------------------------------------------------- one picture
// One picture from the QuasiPC, with the progress (the board's Wi-Fi is the slow part). The board
// serves one request at a time: while it saves another picture this one may wait or drop, so a
// failed or stalled download (nothing for 30 s once its turn came) is tried again, 4 times in all.
async function fetchFile(path, onp) {
  await qa.ready;
  for (let i = 0; ; i++) {
    try { return await onBoard(() => fetchOnce(path, onp)); }
    catch (e) {
      if (i >= 3 || e.status && e.status < 500) throw e;
      onp(0); await new Promise(r => setTimeout(r, 1500 * (i + 1)));
    }
  }
}
async function fetchOnce(path, onp) {
  const ac = new AbortController();
  let dog = setTimeout(() => ac.abort(), 30000);
  const pet = () => { clearTimeout(dog); dog = setTimeout(() => ac.abort(), 30000); };
  try {
    const r = await fetch('/app/fs/get?t=' + encodeURIComponent(qa.token || '') + '&p=' + encodeURIComponent(path), { cache: 'no-store', signal: ac.signal });
    if (!r.ok) { const e = new Error((await r.text()) || 'error ' + r.status); e.status = r.status; throw e; }
    const n = +r.headers.get('content-length') || 0;
    if (!r.body || !r.body.getReader || !n) return new Uint8Array(await r.arrayBuffer());
    const rd = r.body.getReader(), parts = [];
    let at = 0;
    for (;;) {
      const { done, value } = await rd.read();
      if (done) break;
      pet(); parts.push(value); at += value.length; onp(Math.min(1, at / n));
    }
    if (at !== n) throw new Error('the download stopped halfway');
    const b = new Uint8Array(at); at = 0;
    for (const v of parts) { b.set(v, at); at += v.length; }
    return b;
  } catch (e) {
    throw e.name === 'AbortError' ? new Error('the QuasiPC stopped answering') : e;
  } finally { clearTimeout(dog); }
}
// A picture picked on this device, one read at a time and retried: Android gives "NotReadableError"
// ("could not be read, typically due to permission problems") when several big files are read
// together while the encoders hold the memory, or for a moment while the gallery touches a file.
let readQ = Promise.resolve();
// When the phone refuses a file the memory is short: the batch goes on one picture at a time
// (the other lanes stop after their picture) and the read is tried again once they are done.
let solo = false, heavy = () => 0;    // heavy: the pictures being compressed or saved (they hold the memory)
const quiet = async () => { solo = true; for (let t = 0; heavy() > 0 && t < 600; t++) await new Promise(r => setTimeout(r, 100)); };
const viaReader = f => new Promise((ok, no) => { const r = new FileReader(); r.onload = () => ok(r.result); r.onerror = () => no(r.error); r.readAsArrayBuffer(f); });
// A big photo in 1 MB pieces: the phone has to find much less memory at once.
async function inPieces(f, i) {
  const b = new Uint8Array(f.size), P = 1 << 20;
  for (let at = 0; at < f.size; at += P) {
    const piece = f.slice(at, Math.min(f.size, at + P));
    b.set(new Uint8Array(await (i % 2 ? piece.arrayBuffer() : viaReader(piece))), at);
  }
  return b;
}
function readLocal(f) {
  const p = readQ.then(async () => {
    for (let i = 0; ; i++) {
      try { return i ? await inPieces(f, i) : new Uint8Array(await f.arrayBuffer()); }
      catch (e) {
        if (i >= 3) throw new Error(e && e.name === 'NotFoundError' ? 'the file is gone from this device'
          : "this device wouldn't hand the file over: choose it again from the Files app (not the Photos / Gallery picker)");
        if (i === 0) await quiet(); else await new Promise(r => setTimeout(r, 500 * i));
      }
    }
  });
  readQ = p.catch(() => {});
  return p;
}
async function one(it, st) {
  const t0 = performance.now();
  st('read', 0);
  const b = it.file ? await readLocal(it.file) : await fetchFile(it.path, f => st('read', f)), before = b.length;
  st('work');
  const kind = kindOf(b);
  if (!kind) throw new Error('not a JPEG, PNG or WebP picture');
  if (animated(b, kind)) return { skip: 'animated: left as it is' };
  let fmt = S.fmt === 'same' ? kind : S.fmt;
  if (fmt === 'png' && S.png === 'png8') fmt = 'png8';
  const max = +S.size, info = kind === 'jpeg' ? jpegInfo(b) : null;
  const orig = (S.src === 'dev') !== toDev() ? b : null;   // kept only to save it as it was somewhere else
  const mp = mpOf(b, kind, info, max), recycle = mp >= RECYCLE;
  let out, w, h;
  await take(mp);
  try {
    if (fmt === 'png' && kind === 'png' && (!max || Math.max(...pngSize(b)) <= max)) {
      [w, h] = pngSize(b);               // lossless and the same size: OxiPNG on the file itself
      const bytes = b.slice().buffer;
      out = await pool.run({ job: { fmt, bytes } }, [bytes], recycle);
    } else {
      const raw = fmt === 'jpeg' && info && info.icc.length > 0;   // keep the colours as they are, with their profile
      const turns = DECODE ? W_ORIENTS : ORIENTS;
      const orient = info && info.orient > 1 && !turns ? info.orient : 1;   // the browser leaves it sideways: turned here
      if (DECODE) {                      // all of it in a worker: the page sends the file, gets the result
        const keep = b.slice().buffer;   // for a second try (smaller) if the memory runs out
        const job = maxmp => { const bytes = keep.slice(0); return pool.run({ image: { bytes, fmt, q: S.q, raw, orient, max, maxmp, white: fmt === 'jpeg' } }, [bytes], recycle); };
        let r;
        try { r = await job(MAXMP); }
        catch (e) {
          if (!/memory|alloc|RangeError|out of bounds/i.test(e.message) || mp < 4) throw e;
          st('work'); r = await job(Math.max(2, mp / 2)); it.smaller = true;   // the device couldn't hold it: half the megapixels
        }
        out = r.out; w = r.w; h = r.h;
      } else {
        const img = await bitmap(new Blob([b]), raw);
        const p = pixels(img, orient, max, fmt === 'jpeg'); img.close && img.close();
        w = p.w; h = p.h;
        out = await pool.run({ job: { fmt, q: S.q, w, h, px: p.px } }, [p.px], recycle);
      }
    }
  } finally { give(mp); }
  if (fmt === 'jpeg' && info) out = withMeta(out, info, w, h);
  return { out, fmt, kind, before, ms: performance.now() - t0, orig };
}
const EXT = { jpeg: 'jpg', webp: 'webp', png: 'png', png8: 'png' };
function sameFamily(name, fmt) { const e = extOf(name); return EXT[fmt] === e || (fmt === 'jpeg' && (e === 'jpeg' || e === 'jpg')); }
function newName(name, fmt) { return sameFamily(name, fmt) ? name : name.replace(/\.[^.]+$/, '') + '.' + EXT[fmt]; }
// "photo.jpg" -> "photo-compressed.jpg" (with the extension of the new format)
function smallName(name, fmt) { const n = newName(name, fmt), d = n.lastIndexOf('.'); return d > 0 ? n.slice(0, d) + '-compressed' + n.slice(d) : n + '-compressed'; }
async function putFree(path, data) {     // a new name if it's taken: "photo (2).jpg"
  for (let i = 1; i < 50; i++) {
    const p = i === 1 ? path : path.replace(/(\.[^./]+)?$/, ` (${i})$1`);
    try { await put(p, data, false); return p; } catch (e) { if (!/exists/i.test(e.message)) throw e; }
  }
  throw new Error('too many files with this name');
}
// -> the path on the QuasiPC, or '' when it went to this device
async function save(it, r, st) {
  st('save');
  if (toDev()) { await qa.download(r.out ? smallName(it.name, r.fmt) : it.name, r.out || r.orig); return ''; }
  if (S.src === 'dev') {
    const dest = '/' + S.dest.replace(/^\/+|\/+$/g, '');
    return putFree(join(dest === '/' ? '/' : dest, r.out ? smallName(it.name, r.fmt) : it.name), r.out || r.orig);
  }
  const d = dirOf(it.path);
  if (S.out === 'folder') { const p = join(join(d, 'compressed'), smallName(it.name, r.fmt)); await put(p, r.out, true); return p; }
  if (sameFamily(it.name, r.fmt)) { await put(it.path, r.out, true); return it.path; }
  const p = await putFree(join(d, newName(it.name, r.fmt)), r.out);   // another format: the new file, then the old one goes
  for (let t = 0; ; t++) {               // the new one is safe on the card: the original goes (tried twice)
    try { await onBoard(() => qa.fs.rm(it.path), true); break; }
    catch (e) {
      if (t < 1) { await new Promise(ok => setTimeout(ok, 1500)); continue; }
      it.kept = (e && e.message) || String(e);   // both are there now: said in the list and at the end
      break;
    }
  }
  return p;
}

// ---------------------------------------------------------------- the batch
function line(name, cls, txt) {
  const d = document.createElement('div');
  d.innerHTML = '<span class="n"></span><span></span>';
  d.firstChild.textContent = name; d.lastChild.className = cls; d.lastChild.textContent = txt;
  $('res').prepend(d);
}
let failed = [];                         // the pictures of the last batch that failed: "Try them again"
const STAGE = { read: 'reading it: ', work: 'compressing it: ', save: 'saving it: ' };
async function go(again) {
  const todo = Array.isArray(again) ? again : items(); if (!todo.length || running) return;
  if (!Array.isArray(again) && S.src === 'sd' && S.out === 'replace' && !toDev() && !armed) {
    armed = true; $('go').textContent = 'Tap again: the originals will be replaced';
    clearTimeout(go.t); go.t = setTimeout(() => { armed = false; count(); }, 6000); return;
  }
  armed = false; clearTimeout(go.t);
  running = true; stopNow = false;
  $('go').disabled = true; $('run').classList.remove('hide', 'done'); $('runT').className = ''; $('res').textContent = ''; $('stop').disabled = false; $('stop').parentNode.classList.remove('hide');
  document.querySelectorAll('#main select,#main input,#srcT button,#sd .btn,#toD .btn').forEach(e => e.disabled = true);
  let done = 0, ok = 0, before = 0, after = 0, fail = 0, kept = 0;
  const savedAt = [];                    // where the results went: "Open the folder"
  $('open').classList.add('hide');
  failed = []; $('again').classList.add('hide');
  const t0 = performance.now(), total = todo.length;
  const now = new Map();                 // the pictures in progress: item -> [stage, fraction]
  const PART = { read: f => .35 * f, work: () => .5, save: () => .85 };
  const upd = () => {
    let part = 0; for (const [, [g, f]] of now) part += PART[g](f || 0);
    $('barI').style.width = (100 * (done + part) / total) + '%';
    const last = [...now].pop();
    $('now').textContent = last ? last[0].name + ': ' + (last[1][0] === 'read' ? (last[0].file ? 'reading' : 'from the QuasiPC ' + Math.round(100 * (last[1][1] || 0)) + '%')
      : last[1][0] === 'work' ? 'compressing on this device' : toDev() ? 'saving on this device' : 'saving on the QuasiPC') + '…' : '';
    const el = performance.now() - t0, left = done ? el / done * (total - done) : 0;
    $('runT').textContent = stopNow ? 'Stopping after the pictures in progress…' : `${done} of ${total}` + (done && done < total ? ` · about ${sec(left)} left` : '');
    $('runS').textContent = before ? `${kb(before)} → ${kb(after)}: ${kb(before - after)} saved (${Math.round(100 * (before - after) / before)}%)` : '';
  };
  upd();
  tell({ k: 'start', n: total });
  const KB = n => Math.round(n / 1024);
  let k = 0;
  solo = false; heavy = () => [...now.values()].filter(([g]) => g !== 'read').length;
  const lane = async (_, idx) => {
    while (!stopNow && k < todo.length && !(solo && idx > 0)) {
      const it = todo[k++];
      const st = (g, f) => { now.set(it, [g, f]); upd(); };
      if (it.again) {                // one that couldn't be read: now alone, after the others, with a pause
        solo = true; st('read', 0);
        for (let t = 0; heavy() > 0 && t < 600; t++) await new Promise(r => setTimeout(r, 100));
        await new Promise(r => setTimeout(r, 2000 * it.again));
      }
      let pc = -1;                   // this picture's saving for the screen: -1 left as it was, -2 failed
      try {
        const r = await one(it, st);
        if (r.skip) line(it.name, 'k', r.skip);
        else if (r.out.length > r.before * 0.95) {
          if (r.orig) { r.out = null; savedAt.push(await save(it, r, st)); line(it.name, 'k', 'already small: saved as it was'); }
          else line(it.name, 'k', 'already small: left as it is');
        } else {
          savedAt.push(await save(it, r, st));
          ok++; before += r.before; after += r.out.length;
          pc = Math.round(100 - 100 * r.out.length / r.before);
          line(it.name, 'g', `${kb(r.before)} → ${kb(r.out.length)} −${Math.round(100 - 100 * r.out.length / r.before)}%` + (it.smaller ? ' (made smaller: low memory)' : ''));
          if (it.kept) {                 // saved under the new name, but the original couldn't be deleted
            kept++;
            line(it.name, 'e', `saved as ${savedAt[savedAt.length - 1].split('/').pop()}, but the original couldn't be deleted (${it.kept}): both are on the QuasiPC, delete the old one from the NAS`);
            delete it.kept;
          }
        }
      } catch (e) {
        if ((now.get(it) || [])[0] === 'read' && (it.again || 0) < 2 && !stopNow) {   // try it again at the end
          it.again = (it.again || 0) + 1; todo.push(it); now.delete(it); upd(); continue;
        }
        pc = -2; fail++; failed.push(it); const g = (now.get(it) || [])[0]; line(it.name, 'e', (STAGE[g] || '') + (e.message || String(e))); console.log('failed', it.name, g, e); }
      now.delete(it); done++; upd();
      tell({ k: 'file', i: done, n: total, name: it.name, p: pc, b: KB(before), a: KB(after) });
    }
  };
  await Promise.all(Array.from({ length: Math.min(pool.n, todo.length) }, lane));
  while (!stopNow && k < todo.length) await lane(null, 0);   // put back at the end after the other lanes stopped
  running = false;
  document.querySelectorAll('#main select,#main input,#srcT button,#sd .btn,#toD .btn').forEach(e => e.disabled = false);
  $('stop').disabled = true; $('stop').parentNode.classList.add('hide'); $('barI').style.width = '100%';
  if (failed.length) { $('again').textContent = `↻ Try the ${failed.length} that failed again`; $('again').classList.remove('hide'); }
  readyKey = ''; tell({ k: 'end', i: done, n: total, b: KB(before), a: KB(after), ok, f: fail });
  const folder = common(savedAt.filter(p => p).map(dirOf));
  if (folder) { $('open').onclick = () => qa.openFolder(folder); $('open').classList.remove('hide'); }
  win(ok, fail, before, after, `${ok} compressed, ${done - ok - fail} left as they were${fail ? ', ' + fail + ' failed' : ''} · ${sec(performance.now() - t0)}`, kept);
  if (ok) qa.post('/done', '', { n: ok, kb: Math.round((before - after) / 1024) }).then(totals).catch(() => {});
  if (S.src === 'sd') { sel.clear(); list(S.dir); } else { $('pick').value = ''; count(); }
}
// ---------------------------------------------------------------- the reward at the end
// The folder that holds them all (the deepest one in common), or "" when nothing was saved.
function common(dirs) {
  if (!dirs.length) return '';
  let c = dirs[0];
  for (const d of dirs) while (c !== '/' && d !== c && !d.startsWith(c + '/')) c = dirOf(c);
  return c;
}
// The end: a reward when all went well; a warning (some failed) or an error (all failed) else.
function win(ok, fail, before, after, sub, kept) {
  const saved = before - after, pc = before ? Math.round(100 * saved / before) : 0;
  const bad = fail > 0 || kept > 0, none = fail > 0 && !ok;
  if (kept) sub += ` · ${kept} original${kept > 1 ? 's' : ''} could not be deleted`;
  const [em, msg] = none ? ['⚠️', fail > 1 ? `None of the ${fail} pictures could be compressed` : 'The picture could not be compressed']
    : fail ? ['⚠️', `Partly done: ${fail} picture${fail > 1 ? 's' : ''} failed`]
    : kept ? ['⚠️', `Done, but ${kept} original${kept > 1 ? 's are' : ' is'} still there`]
    : !ok ? ['😌', 'Already as small as they get']
    : pc >= 70 ? ['🤩', 'Huge! ' + pc + '% lighter'] : pc >= 40 ? ['🎉', 'Great: ' + pc + '% lighter'] : ['👍', pc + '% lighter'];
  const w = $('runT'); w.innerHTML = '';
  w.className = 'win' + (none ? ' err' : bad ? ' part' : '');
  const e = document.createElement('div'); e.className = 'em'; e.textContent = em;
  const big = document.createElement('div'); big.className = 'big';
  const m = document.createElement('div'); m.className = 'msg'; m.textContent = msg;
  const s2 = document.createElement('div'); s2.className = 'note'; s2.textContent = bad ? sub + ' — the reasons are in the list below.' : sub;
  w.append(e, big, m, s2);
  if (none) {
    big.textContent = 'Error';
    qa.toast(m.textContent, true);
  } else if (ok) {                       // the number counts up (then the confetti, if all went well)
    const t0 = performance.now();
    const f = () => { const k = Math.min(1, (performance.now() - t0) / 1200), v = 1 - Math.pow(1 - k, 3);
      big.textContent = kb(saved * v) + ' saved'; if (k < 1) requestAnimationFrame(f); };
    f();
    if (fail) qa.toast(`${kb(saved)} saved, but ${fail} picture${fail > 1 ? 's' : ''} failed`, true);
    else if (kept) qa.toast(`${kb(saved)} saved, but ${kept} original${kept > 1 ? 's' : ''} could not be deleted: see the list`, true);
    else { confetti($('run')); qa.toast(`${em} ${kb(saved)} saved on ${ok} picture${ok > 1 ? 's' : ''}!`); }
  } else big.textContent = 'Nothing to save';
  $('run').classList.add('done');
}
function confetti(box) {
  const c = document.createElement('canvas'), r = box.getBoundingClientRect();
  c.className = 'conf'; c.width = r.width; c.height = r.height; box.appendChild(c);
  const x = c.getContext('2d'), C = ['#2ec4a6', '#ffd000', '#ff5a5a', '#5ab0ff', '#c77dff', '#fff'];
  const P = Array.from({ length: 140 }, () => ({ x: r.width / 2, y: 70, vx: (Math.random() - .5) * 13, vy: -Math.random() * 11 - 3,
    s: 4 + Math.random() * 5, a: Math.random() * 6, va: (Math.random() - .5) * .4, c: C[Math.random() * C.length | 0] }));
  const t0 = performance.now();
  const f = () => {
    const t = performance.now() - t0;
    x.clearRect(0, 0, c.width, c.height); x.globalAlpha = Math.max(0, Math.min(1, (3200 - t) / 800));
    for (const p of P) { p.vy += .32; p.vx *= .99; p.x += p.vx; p.y += p.vy; p.a += p.va;
      x.save(); x.translate(p.x, p.y); x.rotate(p.a); x.fillStyle = p.c; x.fillRect(-p.s / 2, -p.s / 4, p.s, p.s / 2); x.restore(); }
    t < 3200 ? requestAnimationFrame(f) : c.remove();
  };
  f();
}
$('go').onclick = () => go();
$('again').onclick = () => go(failed.map(it => (delete it.again, it)));
$('stop').onclick = () => { stopNow = true; $('stop').disabled = true; };
function totals(st) { if (st && st.files) $('tot').textContent = `So far: ${st.files} pictures compressed, ${kb(st.kb * 1024)} saved.`; }

// ---------------------------------------------------------------- start
function ready() { tell({ k: 'up' }); $('main').classList.remove('hide'); list(S.dir || '/'); count(); }   // the board: READY TO COMPRESS
(async () => {
  try { const g = await qa.get('/get'); if (g.cfg && typeof g.cfg == 'object') Object.assign(S, g.cfg); totals(g.stats); } catch (e) {}
  if (!LEVELS[S.lvl] && S.lvl !== 'own') { S.lvl = 'mid'; S.q = LEVELS.mid[0]; }
  showSettings();
  tell({ k: 'load' });                   // the board says LOADING until the speed test is over
  check();
})();
