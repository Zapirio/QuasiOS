// Library: the shelf, Add and the reader. Everything is kept in /Library on the board's microSD:
// one file per thing (Articles, PDFs, Books, AI chats, Pictures, Documents, or a folder of your
// own), the small pictures of the shelf in /Library/.covers and the list with tags, favourites,
// where you stopped... in /Library/library.json. The list can always be made again from the
// files (the articles and chats keep their facts inside, in <meta>).
// Copyright 2026 Zapirio. Licensed under the Apache License, Version 2.0.
'use strict';

const $ = id => document.getElementById(id);
const ROOT = '/Library', INDEX = ROOT + '/library.json', COVERS = ROOT + '/.covers';
const FOLDER = { article: 'Articles', chat: 'AI chats', pdf: 'PDFs', book: 'Books', image: 'Pictures', file: 'Documents' };
const ICON = { article: '📰', chat: '💬', pdf: '📄', book: '📕', image: '🖼️', file: '📎' };
const KNAME = { article: 'Articles', chat: 'AI chats', pdf: 'PDFs', book: 'Books', image: 'Pictures', file: 'Other' };
const STD = new Set(Object.values(FOLDER).map(s => s.toLowerCase()));
const BASE = new URL('f/', location.href).href;
const MONTHS = ['January', 'February', 'March', 'April', 'May', 'June', 'July', 'August', 'September', 'October', 'November', 'December'];

let IDX = { v: 1, prefs: {}, items: [] }, loaded = false;
const S = { sec: 'all', kind: '', when: '', by: 'a', sort: 'new', tags: new Set(), q: '', shown: 60 };
const toast = (t, err) => qa.toast(t, err);
const errMsg = e => (e && e.message) || String(e);
const newId = () => Date.now().toString(36) + Math.random().toString(36).slice(2, 5);
const fold = s => String(s || '').normalize('NFD').replace(/[\u0300-\u036f]/g, '').toLowerCase();
const day = ms => { if (!ms) return ''; const d = new Date(ms); return d.getDate() + ' ' + MONTHS[d.getMonth()].slice(0, 3) + ' ' + d.getFullYear(); };
const extOf = n => (/\.([a-z0-9]{1,10})$/i.exec(n) || [, ''])[1].toLowerCase();
const baseName = p => p.slice(p.lastIndexOf('/') + 1);
const size = b => b > 1048576 ? (b / 1048576).toFixed(1) + ' MB' : Math.max(1, Math.round(b / 1024)) + ' KB';
function kindOfExt(e) {
  if (e === 'pdf') return 'pdf';
  if (e === 'epub') return 'book';
  if (/^(jpe?g|png|gif|webp|avif|bmp|svg|heic|heif)$/.test(e)) return 'image';
  if (/^(html?|xhtml|mhtml?|webarchive|md|markdown|txt)$/.test(e)) return 'article';
  return 'file';
}
function fileName(title, id, ext) {
  let t = String(title || 'Untitled').replace(/[\\/:*?"<>|#%\u0000-\u001f\u007f]/g, ' ').replace(/\s+/g, ' ').trim().replace(/^[.\s]+|[.\s]+$/g, '');
  if ([...t].length > 70) t = [...t].slice(0, 70).join('').trim();
  return (t || 'Untitled') + ' (' + id + ').' + ext;
}
const idOfName = n => (/\(([0-9a-z]{9,13})\)\.[a-z0-9]+$/i.exec(n) || [])[1] || '';
const titleOfName = n => n.replace(/\.[a-z0-9]{1,10}$/i, '').replace(/\s*\([0-9a-z]{9,13}\)$/i, '').replace(/[_]+/g, ' ').trim() || n;

// ---------- the list on the card ----------
async function readIndex() {                 // -> the list, or null when there is none yet
  let b;
  try { b = await qa.fs.get(INDEX); } catch (e) { if (/no such|not found|404/i.test(errMsg(e))) return null; throw e; }
  let j;
  try { j = JSON.parse(await b.text()); } catch (e) { return null; }
  return { v: 1, prefs: j.prefs && typeof j.prefs === 'object' ? j.prefs : {}, items: Array.isArray(j.items) ? j.items.filter(x => x && x.id && x.f) : [] };
}
let chain = Promise.resolve();
// a change: the list is read again first (another phone may have changed it), changed, written back
function mutate(fn) {
  const p = chain.then(async () => {
    const cur = (await readIndex()) || IDX;             // if it can't be read (no network), nothing is written
    fn(cur);
    await put(INDEX, JSON.stringify(cur), true);
    IDX = cur;
  });
  chain = p.catch(() => {});
  return p;
}
const byId = id => IDX.items.find(x => x.id === id);
function change(id, f) {                     // one thing changed, here at once and then on the card
  const it = byId(id); if (it) f(it);
  return mutate(c => { const x = c.items.find(y => y.id === id); if (x) f(x); }).catch(e => toast('Not saved: ' + errMsg(e), true));
}
let boardWas = '';
function board(o) {
  o = o || { n: IDX.items.length, u: IDX.items.filter(x => !x.st).length };
  const s = JSON.stringify(o);
  if (s === boardWas) return;
  boardWas = s;
  qa.post('/now', o).catch(() => {});
}

// ---------- the files on the card -> the list ----------
async function tree(dir, depth, out) {
  let l;
  try { l = await qa.fs.list(dir); } catch (e) { if (/no such/i.test(errMsg(e))) return; throw e; }
  for (const e of l) {
    if (e.n.startsWith('.')) continue;
    const p = dir + '/' + e.n;
    if (e.d) { if (depth < 4) await tree(p, depth + 1, out); }
    else if (!(dir === ROOT && e.n === 'library.json')) out.push({ p, s: e.s, t: e.t });
  }
}
async function itemOfFile(f) {               // a file put on the card some other way (or a lost list)
  const n = baseName(f.p), e = extOf(n);
  const parts = f.p.slice(ROOT.length + 1).split('/').slice(0, -1);
  const it = { id: idOfName(n) || newId(), k: kindOfExt(e), t: titleOfName(n), f: f.p, s: f.s, a: (f.t || 0) * 1000 || Date.now(), d: 0,
    tags: parts.filter(x => !STD.has(x.toLowerCase())), fav: 0, st: 0 };
  if (parts[0] && parts[0].toLowerCase() === 'ai chats' && e.startsWith('htm')) it.k = 'chat';
  if (/^html?$/.test(e) && f.s < 30e6) {
    try {
      const { meta } = readStored(await (await qa.fs.get(f.p)).text());
      if (meta.kind) {
        it.k = meta.kind === 'chat' ? 'chat' : 'article';
        it.t = meta.title || it.t; it.src = meta.source || undefined; it.site = meta.site || undefined; it.by = meta.author || undefined;
        it.d = Date.parse(meta.date) || 0; it.key = meta.key || undefined;
        if (meta.tags) it.tags = [...new Set(it.tags.concat(meta.tags.split(',').map(s => s.trim()).filter(Boolean)))];
        if (Date.parse(meta.saved)) it.a = Date.parse(meta.saved);
      } else it.t = meta.title || it.t;
    } catch (x) {}
  }
  return it;
}
let scanning = false;
async function rescan(loud) {
  if (scanning) return;
  scanning = true;
  try {
    const files = [];
    await tree(ROOT, 0, files);
    let covers = new Set();
    try { covers = new Set((await qa.fs.list(COVERS)).map(e => e.n)); } catch (e) {}
    const here = new Set(files.map(f => f.p));
    const known = new Set(IDX.items.map(i => i.f));
    const gone = IDX.items.filter(i => !here.has(i.f)).map(i => i.id);
    const fresh = [];
    for (const f of files) if (!known.has(f.p) && !/(^|\/)\.part-/.test(f.p)) { const it = await itemOfFile(f); if (covers.has(it.id + '.jpg')) it.c = 1; fresh.push(it); }
    if (gone.length || fresh.length) {
      await mutate(c => {
        c.items = c.items.filter(i => !gone.includes(i.id) || here.has(i.f));
        const paths = new Set(c.items.map(i => i.f)), ids = new Set(c.items.map(i => i.id));
        for (const it of fresh) if (!paths.has(it.f)) { if (ids.has(it.id)) it.id = newId(); c.items.push(it); ids.add(it.id); }
      });
      // a lost list: the pictures of things no longer there are removed
      const ids = new Set(IDX.items.map(i => i.id));
      for (const n of covers) if (!ids.has(n.replace(/\.jpg$/, ''))) qa.fs.rm(COVERS + '/' + n).catch(() => {});
    }
    if (loud) toast(fresh.length || gone.length ? (fresh.length ? fresh.length + ' new' : '') + (fresh.length && gone.length ? ', ' : '') + (gone.length ? gone.length + ' no longer there' : '') : 'Nothing new on the microSD');
  } catch (e) { if (loud) toast('Can\'t look at the microSD: ' + errMsg(e), true); }
  finally { scanning = false; }
  render();
}

// ---------- the shelf ----------
const dateOf = it => S.by === 'd' ? (it.d || it.a) : it.a;
function pass(it, skip) {
  if (skip !== 'sec') {
    if (S.sec === 'fav' && !it.fav) return false;
    if (S.sec === 'recent' && !it.o) return false;
    if (S.sec === 'todo' && it.st === 2) return false;
    if (S.sec === 'done' && it.st !== 2) return false;
  }
  if (skip !== 'kind' && S.kind && it.k !== S.kind) return false;
  if (S.when) {
    const t = dateOf(it), now = Date.now();
    if (/^\d+$/.test(S.when)) { if (t < now - S.when * 864e5) return false; }
    else { const d = new Date(t); if (S.when[0] === 'y' ? d.getFullYear() !== +S.when.slice(1) : d.getFullYear() + '-' + (d.getMonth() + 1) !== S.when.slice(1)) return false; }
  }
  if (skip !== 'tags') for (const t of S.tags) if (!(it.tags || []).includes(t)) return false;
  if (S.q) {
    const hay = fold([it.t, it.site, it.by, (it.tags || []).join(' '), baseName(it.f), KNAME[it.k]].join(' '));
    for (const w of fold(S.q).split(/\s+/)) if (w && !hay.includes(w)) return false;
  }
  return true;
}
function shown() {
  const l = IDX.items.filter(it => pass(it));
  if (S.sec === 'recent') return l.sort((a, b) => b.o - a.o).slice(0, 50);
  const s = S.sort;
  return l.sort(s === 'title' ? (a, b) => a.t.localeCompare(b.t) : s === 'opened' ? (a, b) => (b.o || 0) - (a.o || 0) || b.a - a.a :
    s === 'old' ? (a, b) => dateOf(a) - dateOf(b) : (a, b) => dateOf(b) - dateOf(a));
}
function whenOptions() {
  const years = {}, months = {};
  for (const it of IDX.items) { const d = new Date(dateOf(it)), y = d.getFullYear(); years[y] = (years[y] || 0) + 1; const m = y + '-' + (d.getMonth() + 1); months[m] = (months[m] || 0) + 1; }
  let h = '<option value="">📅 Any time</option><option value="7">Last 7 days</option><option value="30">Last 30 days</option><option value="365">Last 12 months</option>';
  for (const y of Object.keys(years).sort((a, b) => b - a)) {
    h += '<optgroup label="' + y + '"><option value="y' + y + '">All of ' + y + ' (' + years[y] + ')</option>';
    for (let m = 12; m >= 1; m--) if (months[y + '-' + m]) h += '<option value="m' + y + '-' + m + '">' + MONTHS[m - 1] + ' ' + y + ' (' + months[y + '-' + m] + ')</option>';
    h += '</optgroup>';
  }
  const sel = $('when');
  if (sel.dataset.h !== h) { sel.innerHTML = h; sel.dataset.h = h; }
  sel.value = S.when;
  if (sel.value !== S.when) { S.when = ''; sel.value = ''; }
}
const coverURL = new Map();
let coverQ = [], coverBusy = 0;
function wantCover(img, it) {
  if (coverURL.has(it.id)) { img.src = coverURL.get(it.id); return; }
  coverQ.push([img, it]); pumpCovers();
}
function pumpCovers() {
  while (coverBusy < 2 && coverQ.length) {
    const [img, it] = coverQ.shift();
    if (!img.isConnected) continue;
    coverBusy++;
    qa.fs.get(COVERS + '/' + it.id + '.jpg').then(b => { const u = URL.createObjectURL(b); coverURL.set(it.id, u); img.src = u; img.hidden = false; },
      () => { coverURL.set(it.id, ''); }).finally(() => { coverBusy--; pumpCovers(); });
  }
}
const coverIO = new IntersectionObserver(es => es.forEach(e => {
  if (!e.isIntersecting) return;
  coverIO.unobserve(e.target);
  const img = e.target.querySelector('img[data-id]'), it = img && byId(img.dataset.id); if (it) wantCover(img, it);
}), { rootMargin: '400px' });
function render() {
  if (!loaded) return;
  const all = IDX.items;
  $('sum').textContent = all.length ? all.length + (all.length === 1 ? ' thing' : ' things') + ' · ' + all.filter(x => !x.st).length + ' not read yet' : 'Empty: add something';
  document.querySelectorAll('#secs button').forEach(b => b.classList.toggle('on', b.dataset.s === S.sec));
  document.querySelectorAll('#by button').forEach(b => b.classList.toggle('on', b.dataset.b === S.by));
  $('sort').value = S.sort; $('sort').disabled = S.sec === 'recent';
  const kc = {}; all.filter(it => pass(it, 'kind')).forEach(it => kc[it.k] = (kc[it.k] || 0) + 1);
  $('kinds').innerHTML = '<button class="chip' + (S.kind ? '' : ' on') + '" data-k="">All</button>' + Object.keys(KNAME).filter(k => kc[k] || S.kind === k)
    .map(k => '<button class="chip' + (S.kind === k ? ' on' : '') + '" data-k="' + k + '">' + ICON[k] + ' ' + KNAME[k] + ' <small>' + (kc[k] || 0) + '</small></button>').join('');
  whenOptions();
  const tc = {}; all.filter(it => pass(it, 'tags')).forEach(it => (it.tags || []).forEach(t => tc[t] = (tc[t] || 0) + 1));
  for (const t of S.tags) if (!tc[t]) tc[t] = 0;
  const tl = Object.keys(tc).sort((a, b) => (S.tags.has(b) - S.tags.has(a)) || tc[b] - tc[a] || a.localeCompare(b)).slice(0, 60);
  $('tags').innerHTML = tl.length ? '<span class="chip" style="border:0;padding-left:0;cursor:default">🏷️</span>' + tl.map(t => '<button class="chip' + (S.tags.has(t) ? ' on' : '') + '" data-t="' + esc(t) + '">' + esc(t) + ' <small>' + tc[t] + '</small></button>').join('') : '';
  const l = shown();
  const list = $('list');
  if (!l.length) {
    list.innerHTML = '<div class="empty">' + (all.length ? 'Nothing here with these filters.' : 'The library is empty.<br>Tap <b>＋ Add</b>: a saved web page, a PDF, a book, your AI chats…') + '</div>';
  } else {
    list.innerHTML = l.slice(0, S.shown).map(it => {
      const meta = [ICON[it.k], it.site || it.by || (it.k === 'file' ? extOf(it.f).toUpperCase() : ''), day(S.by === 'd' && it.d ? it.d : it.a), it.n && it.k === 'pdf' ? it.n + ' p.' : ''].filter(Boolean).join(' · ');
      return '<div class="it" data-id="' + it.id + '"><div class="cv">' + (it.c ? '<img data-id="' + it.id + '" alt="" hidden>' : '') + '<span' + (it.c ? ' class="ph"' : '') + '>' + ICON[it.k] + '</span></div>' +
        '<div class="tx"><div class="tt">' + (it.st ? '' : '<span class="new">● </span>') + esc(it.t) + '</div><div class="mt">' + esc(meta) + '</div>' +
        ((it.tags || []).length ? '<div class="tg">' + it.tags.slice(0, 6).map(t => '<span>' + esc(t) + '</span>').join('') + '</div>' : '') +
        (it.st === 1 && it.p > 0.02 && it.p < 0.98 ? '<div class="prog"><i style="width:' + Math.round(it.p * 100) + '%"></i></div>' : '') +
        '</div><button class="star' + (it.fav ? ' on' : '') + '" data-f="' + it.id + '" aria-label="Favourite">' + (it.fav ? '★' : '☆') + '</button></div>';
    }).join('');
    list.querySelectorAll('img[data-id]').forEach(img => {
      img.onload = () => { img.hidden = false; const s = img.nextElementSibling; if (s) s.hidden = true; };
      const u = coverURL.get(img.dataset.id);
      if (u) img.src = u; else if (u !== '') coverIO.observe(img.parentElement);   // a hidden picture is never "seen": its box is
    });
  }
  $('more').hidden = l.length <= S.shown;
  board();
}

$('secs').onclick = e => { const b = e.target.closest('button'); if (!b) return; S.sec = b.dataset.s; S.shown = 60; render(); };
$('kinds').onclick = e => { const b = e.target.closest('button'); if (!b) return; S.kind = b.dataset.k; S.shown = 60; render(); };
$('tags').onclick = e => { const b = e.target.closest('button[data-t]'); if (!b) return; const t = b.dataset.t; S.tags.has(t) ? S.tags.delete(t) : S.tags.add(t); S.shown = 60; render(); };
$('by').onclick = e => { const b = e.target.closest('button'); if (!b) return; S.by = b.dataset.b; render(); };
$('when').onchange = () => { S.when = $('when').value; S.shown = 60; render(); };
$('sort').onchange = () => { S.sort = $('sort').value; render(); };
let qT;
$('q').oninput = () => { clearTimeout(qT); qT = setTimeout(() => { S.q = $('q').value.trim(); S.shown = 60; render(); }, 200); };
$('more').onclick = () => { S.shown += 60; render(); };
$('rescan').onclick = () => rescan(true);
$('list').onclick = e => {
  const f = e.target.closest('[data-f]');
  if (f) { e.stopPropagation(); const it = byId(f.dataset.f); if (it) { change(it.id, x => x.fav = x.fav ? 0 : 1); render(); } return; }
  const r = e.target.closest('.it'); if (r) openItem(r.dataset.id);
};

// ---------- Add ----------
$('addB').onclick = () => { $('add').hidden = !$('add').hidden; if (!$('add').hidden) $('add').scrollIntoView({ block: 'start', behavior: 'smooth' }); };
const drop = $('drop');
['dragenter', 'dragover'].forEach(t => drop.addEventListener(t, e => { e.preventDefault(); drop.classList.add('over'); }));
['dragleave', 'drop'].forEach(t => drop.addEventListener(t, () => drop.classList.remove('over')));
drop.addEventListener('drop', e => { e.preventDefault(); if (e.dataTransfer.files.length) addFiles([...e.dataTransfer.files]); });
$('files').onchange = () => { const f = [...$('files').files]; $('files').value = ''; if (f.length) addFiles(f); };
const tagsIn = s => [...new Set(String(s || '').split(',').map(t => t.trim().replace(/\s+/g, ' ').slice(0, 40)).filter(Boolean))].slice(0, 20);
function job(name) {
  const d = document.createElement('div'); d.className = 'j';
  d.innerHTML = '<span class="n"></span><span class="s">…</span>';
  d.firstChild.textContent = name;
  $('jobs').prepend(d);
  while ($('jobs').children.length > 30) $('jobs').lastChild.remove();
  return (t, cls) => { d.lastChild.textContent = t; d.lastChild.className = 's ' + (cls || ''); };
}
// the board answers no CORS "preflight": a Blob with a type (a file picked on the phone) would make the
// browser ask first, and fail. The same bytes without a type go straight.
const put = (p, data, over) => qa.fs.put(p, data instanceof Blob && data.type ? data.slice(0, data.size, '') : data, over);
async function writeNew(path, data) {        // never over another file: a name taken gets " 2"
  for (let k = 1; k < 50; k++) {
    const p = k === 1 ? path : path.replace(/(\.[a-z0-9]+)$/i, ' ' + k + '$1');
    try { await put(p, data, false); return p; } catch (e) { if (!/exists/i.test(errMsg(e))) throw e; }
  }
  throw new Error('too many files with this name');
}
// a new thing on the shelf: its file, its small picture, then the list
async function keep(it, data, ext, cover) {
  it.id = it.id || newId();
  it.t = (it.t || 'Untitled').replace(/\s+/g, ' ').trim().slice(0, 300);
  it.f = await writeNew(ROOT + '/' + FOLDER[it.k] + '/' + fileName(it.t, it.id, ext), data);
  it.s = data instanceof Blob ? data.size : typeof data === 'string' ? new Blob([data]).size : data.byteLength;
  it.a = Date.now(); it.st = 0; it.fav = 0;
  if (cover) { try { await put(COVERS + '/' + it.id + '.jpg', cover, true); it.c = 1; } catch (e) {} }
  for (const k of Object.keys(it)) if (it[k] === undefined || it[k] === '' || it[k] === null) delete it[k];
  await mutate(c => { c.items = c.items.filter(x => x.f !== it.f && x.id !== it.id); c.items.push(it); });
  render();
  return it;
}
async function keepPage(info, tags, src) {
  const it = { k: info.kind === 'chat' ? 'chat' : 'article', t: info.title, src: info.src || src, site: info.site, by: info.by, d: info.date || 0,
    tags: [...new Set((info.kind === 'chat' && info.site ? [info.site] : []).concat(tags))], key: info.key, n: info.pics };
  const html = storedHTML({ ...info, title: it.t || 'Untitled', kind: it.k, tags: it.tags, src: it.src });
  return keep(it, html, 'html', info.cover);
}
let PJ = null;
// PDF.js's own Worker: a classic one that imports it (in the app's sandbox, module Workers made
// from a blob don't start); if it can't start, PDF.js does the work on this page.
async function pdfjs() {
  if (PJ) return PJ;
  const m = await import(BASE + 'pdf.min.mjs');
  const w = await new Promise(y => {
    let w;
    try { w = new Worker(URL.createObjectURL(new Blob([`import(${JSON.stringify(BASE + 'pdf.worker.min.mjs')}).catch(e => postMessage({ qaFail: String(e) }))`], { type: 'text/javascript' }))); }
    catch (e) { y(null); return; }
    const done = ok => { clearTimeout(t); w.removeEventListener('message', on); w.onerror = null; if (!ok) w.terminate(); y(ok ? w : null); };
    const on = e => done(!(e.data && e.data.qaFail));
    const t = setTimeout(() => done(false), 30000);
    w.addEventListener('message', on); w.onerror = () => done(false);
  });
  if (w) m.GlobalWorkerOptions.workerPort = w; else m.GlobalWorkerOptions.workerSrc = BASE + 'pdf.worker.min.mjs';
  return PJ = m;
}
async function openPdf(bytes) {
  const m = await pdfjs();
  try { return await m.getDocument({ data: bytes, wasmUrl: BASE, isEvalSupported: false, useSystemFonts: true }).promise; }
  catch (e) { throw new Error(e && e.name === 'PasswordException' ? 'this PDF has a password' : 'can\'t read this PDF: ' + errMsg(e)); }
}
async function pageCanvas(doc, n, width) {
  const p = await doc.getPage(n);
  const v1 = p.getViewport({ scale: 1 }), vp = p.getViewport({ scale: width / v1.width });
  const c = document.createElement('canvas');
  c.width = Math.round(vp.width); c.height = Math.round(vp.height);
  await p.render({ canvasContext: c.getContext('2d'), viewport: vp, background: '#fff' }).promise;
  p.cleanup();
  return c;
}
const pdfClose = d => { try { d.loadingTask ? d.loadingTask.destroy() : d.destroy(); } catch (e) {} };
const pdfDate = s => { const m = /D:(\d{4})(\d{2})?(\d{2})?/.exec(s || ''); return m ? Date.UTC(+m[1], (+m[2] || 1) - 1, +m[3] || 1) : 0; };
async function addPdf(f, tags) {
  let t = titleOfName(f.name), d = 0, n = 0, by, cover = null;
  try {
    const doc = await openPdf(new Uint8Array(await f.arrayBuffer()));
    n = doc.numPages;
    try {
      const md = await doc.getMetadata(), i = md && md.info || {};
      const mt = String(i.Title || '').trim();
      if (mt.length > 3 && !/^(untitled|microsoft word|document\d*$|\S+\.(docx?|pdf|odt|pages)$)/i.test(mt) && !/^[\w-]+\.\w{2,4}$/.test(mt)) t = mt;
      if (i.Author) by = String(i.Author).slice(0, 100);
      d = pdfDate(i.CreationDate);
    } catch (e) {}
    try { const c = await pageCanvas(doc, 1, 240); cover = await new Promise(y => c.toBlob(y, 'image/jpeg', 0.75)); } catch (e) {}
    pdfClose(doc);
  } catch (e) { if (!/password/.test(errMsg(e))) throw e; }
  return keep({ k: 'pdf', t, d, n, by, tags }, f, 'pdf', cover);
}
async function addBook(f, tags) {
  const b = await epubOpen(f);
  let cover = null;
  if (b.cover) try { cover = await coverOf(new Blob([await b.z.get(b.cover)])); } catch (e) {}
  return keep({ k: 'book', t: b.title || titleOfName(f.name), by: b.by || undefined, d: Date.parse(b.date) || (/^\d{4}$/.test(b.date) ? Date.UTC(+b.date, 0, 1) : 0), n: b.spine.length, tags }, f, 'epub', cover);
}
function textToHTML(t) { return t.split(/\n\s*\n/).map(p => '<p>' + esc(p.trim()).replace(/\n/g, '<br>') + '</p>').join(''); }
async function addText(f, tags, e) {
  const t = await f.text();
  const body = e === 'txt' ? textToHTML(t) : md(t);
  const h = /^\s*#\s+(.+)$/m.exec(t), first = t.trim().split('\n')[0] || '';
  return keepPage({ kind: 'article', title: (e !== 'txt' && h ? h[1] : titleOfName(f.name)) || first.slice(0, 80), date: f.lastModified || 0, body: fragHTML(html2frag(body)) }, tags);
}
async function charsetOf(f) {
  const head = bin(new Uint8Array(await f.slice(0, 4096).arrayBuffer()));
  return (/<meta[^>]+charset=["']?([\w-]+)/i.exec(head) || [])[1];
}
async function addFiles(list) {
  const tags = tagsIn($('addTags').value), whole = $('whole').checked;
  // pictures picked together with a plain .html page ("Webpage, complete"): its pictures, not things of their own
  const htmls = list.filter(f => /^html?$/.test(extOf(f.name)));
  let used = new Set();
  if (htmls.length) {
    const names = new Set();
    for (const h of htmls) (await h.text()).replace(/(?:src|srcset|data-src)\s*=\s*["']([^"']+)["']/gi, (m, u) => { u.split(/,\s+/).forEach(x => { const n = decodeURIComponent((x.trim().split(/\s+/)[0].split(/[?#]/)[0].split('/').pop() || '')).toLowerCase(); if (n) names.add(n); }); });
    used = new Set(list.filter(f => kindOfExt(extOf(f.name)) === 'image' && names.has(f.name.toLowerCase())));
  }
  const pics = [...used];
  let ok = 0;
  for (const f of list) {
    if (used.has(f)) continue;
    const say = job(f.name), e = extOf(f.name);
    try {
      let it = null;
      if (e === 'mhtml' || e === 'mht') { say('reading…'); it = await keepPage(await pageToItem(parseMhtml(new Uint8Array(await f.arrayBuffer())), whole), tags); }
      else if (e === 'webarchive') { say('reading…'); it = await keepPage(await pageToItem(parseWebarchive(new Uint8Array(await f.arrayBuffer())), whole), tags); }
      else if (/^x?html?$/.test(e)) { say('reading…'); const cs = await charsetOf(f); it = await keepPage(await pageToItem({ html: decode(new Uint8Array(await f.arrayBuffer()), cs), base: '' }, whole, pics), tags); }
      else if (e === 'pdf') { say('reading…'); it = await addPdf(f, tags); }
      else if (e === 'epub') { say('reading…'); it = await addBook(f, tags); }
      else if (e === 'md' || e === 'markdown' || e === 'txt') it = await addText(f, tags, e);
      else if (e === 'zip' || e === 'json') {
        say('looking for chats…');
        const chats = await chatsIn(f, e);
        if (chats) { say(chats.length + ' chats: pick them', 'ok'); pickChats(chats, tags); continue; }
        it = await keep({ k: 'file', t: titleOfName(f.name), d: f.lastModified || 0, tags }, f, e);
      } else if (kindOfExt(e) === 'image') {
        say('saving…');
        it = await keep({ k: 'image', t: titleOfName(f.name), d: f.lastModified || 0, tags }, f, e, await coverOf(f));
      } else { say('saving…'); it = await keep({ k: 'file', t: titleOfName(f.name), d: f.lastModified || 0, tags }, f, e || 'bin'); }
      say('✓ ' + KNAME[it.k].replace(/s$/, ''), 'ok'); ok++;
    } catch (x) { say('✗ ' + errMsg(x), 'bad'); }
  }
  if (ok) toast(ok === 1 ? 'Saved in the library' : ok + ' things saved in the library');
}
async function chatsIn(f, e) {
  let text;
  if (e === 'json') text = await f.text();
  else {
    let z; try { z = await unzip(f); } catch (x) { return null; }
    const n = z.names.find(n => /(^|\/)conversations\.json$/i.test(n));
    if (!n) return null;
    text = new TextDecoder().decode(await z.get(n));
  }
  let j; try { j = JSON.parse(text); } catch (x) { return null; }
  const c = chatsOf(j);
  return c.length ? c : null;
}
// the chats of an export: pick which ones to keep
let pickList = [], pickTags = [];
function pickChats(chats, tags) {
  pickList = chats; pickTags = tags;
  const had = new Set(IDX.items.map(i => i.key).filter(Boolean));
  chats.forEach(c => { c.had = had.has(c.key); c.on = !c.had; });
  $('pickT').textContent = chats.length + ' chats with ' + [...new Set(chats.map(c => c.ai))].join(' and ');
  $('pickQ').value = '';
  $('pick').hidden = false;
  drawPick();
  $('pick').scrollIntoView({ block: 'start', behavior: 'smooth' });
}
function drawPick() {
  const q = fold($('pickQ').value.trim());
  $('convs').innerHTML = pickList.map((c, i) => (q && !fold(c.title).includes(q)) ? '' :
    '<label class="conv' + (c.had ? ' had' : '') + '"><input type="checkbox" data-i="' + i + '"' + (c.on ? ' checked' : '') + (c.had ? ' disabled' : '') + '><span>' + esc(c.title) +
    '<small>' + [day(c.date), c.n + ' messages', c.had ? 'already in the library' : ''].filter(Boolean).join(' · ') + '</small></span></label>').join('') || '<div class="empty">No chat with these words</div>';
  const n = pickList.filter(c => c.on).length;
  $('pickN').textContent = n + ' chosen';
  $('pickGo').textContent = n ? 'Save ' + n : 'Save';
  $('pickGo').disabled = !n;
}
$('pickQ').oninput = drawPick;
$('convs').onchange = e => { const i = e.target.dataset.i; if (i !== undefined) { pickList[i].on = e.target.checked; drawPick(); } };
const visiblePicks = () => { const q = fold($('pickQ').value.trim()); return pickList.filter(c => !c.had && (!q || fold(c.title).includes(q))); };
$('pickAll').onclick = () => { visiblePicks().forEach(c => c.on = true); drawPick(); };
$('pickNone').onclick = () => { visiblePicks().forEach(c => c.on = false); drawPick(); };
$('pickX').onclick = () => { $('pick').hidden = true; pickList = []; };
$('pickGo').onclick = async () => {
  const todo = pickList.filter(c => c.on && !c.had);
  $('pickGo').disabled = true;
  const say = job(todo.length + ' chats');
  let ok = 0, bad = 0;
  for (const c of todo) {
    say((ok + bad + 1) + ' / ' + todo.length + '…');
    try {
      const body = fragHTML(html2frag(chatHTML(c.msgs().map(m => ({ who: m.who, html: md(m.text) })), c.ai)));
      await keepPage({ kind: 'chat', title: c.title, site: c.ai, date: c.date, body, key: c.key }, pickTags);
      c.had = true; c.on = false; ok++;
    } catch (x) { bad++; }
  }
  say('✓ ' + ok + ' saved' + (bad ? ', ' + bad + ' not' : ''), bad ? 'bad' : 'ok');
  toast(ok === 1 ? '1 chat saved' : ok + ' chats saved');
  $('pick').hidden = true;
};
// paste: an article or a chat copied from a page, or Markdown
$('paste').addEventListener('paste', e => {
  const cd = e.clipboardData; if (!cd) return;
  const h = cd.getData('text/html'), t = cd.getData('text/plain');
  e.preventDefault();
  const frag = h ? html2frag(h, { base: $('pSrc').value.trim() }) : html2frag(/(^|\n)\s*(#{1,6}\s|[-*]\s|\d+\.\s|```|>\s)|\*\*|\[[^\]]+\]\(/.test(t) ? md(t) : textToHTML(t));
  const sel = getSelection();
  if (sel.rangeCount && $('paste').contains(sel.anchorNode)) { const r = sel.getRangeAt(0); r.deleteContents(); r.insertNode(frag); r.collapse(false); }
  else $('paste').appendChild(frag);
});
$('pClear').onclick = () => { $('paste').innerHTML = ''; $('pTitle').value = ''; $('pSrc').value = ''; };
$('pSave').onclick = async () => {
  const box = $('paste');
  if (!box.textContent.trim() && !box.querySelector('img')) { toast('Paste something first', true); return; }
  const src = $('pSrc').value.trim();
  const d = new DOMParser().parseFromString('<!doctype html><body>' + box.innerHTML, 'text/html');
  for (const im of d.querySelectorAll('img')) {                  // the pictures kept inside, if their site lets us
    const s = im.getAttribute('src') || '';
    if (!/^https?:/i.test(s)) continue;
    try { const r = await fetch(s, { mode: 'cors' }); if (r.ok) { const sm = await shrink(await r.blob()); if (sm) im.setAttribute('src', await dataURL(sm)); } } catch (e) {}
  }
  const frag = clean(d.body, { base: src });
  const kind = $('pKind').value;
  let title = $('pTitle').value.trim();
  if (!title) { const h = frag.querySelector('h1,h2,h3'); title = (h ? h.textContent : box.textContent).trim().replace(/\s+/g, ' ').slice(0, 80); }
  let site = ''; try { site = src ? new URL(src).hostname.replace(/^www\./, '') : ''; } catch (e) {}
  const ai = kind === 'chat' ? (aiOf(site) || '') : '';
  const tags = tagsIn($('addTags').value).concat(kind === 'note' ? ['Notes'] : []);
  try {
    await keepPage({ kind: kind === 'chat' ? 'chat' : 'article', title, site: ai || site, src: /^https?:/i.test(src) ? src : '', date: 0, body: fragHTML(frag) }, tags);
    toast('Saved in the library');
    $('pClear').onclick();
  } catch (e) { toast('Not saved: ' + errMsg(e), true); }
};

// ---------- the reader ----------
let R = null;            // { it, blob, blocks, io, close(), book, ... }
const rd = $('rd');
function prefs() { const p = IDX.prefs || {}; return { fs: p.fs >= 13 && p.fs <= 34 ? p.fs : 19, th: ['dark', 'sepia', 'light'].includes(p.th) ? p.th : 'dark', font: p.font === 'sans' ? 'sans' : 'serif' }; }
let prefT;
function setPref(k, v) {
  IDX.prefs = Object.assign({}, IDX.prefs, { [k]: v });
  applyPrefs();
  clearTimeout(prefT); prefT = setTimeout(() => mutate(c => { c.prefs = Object.assign({}, c.prefs, { [k]: v }); }).catch(() => {}), 1500);
}
function applyPrefs() {
  const p = prefs();
  rd.style.setProperty('--fs', p.fs + 'px');
  rd.classList.remove('dark', 'sepia', 'light', 'serif', 'sans');
  if (!rd.classList.contains('pdf')) rd.classList.add(p.th, p.font);
  $('eFont').value = p.font;
}
function head(it) {
  const mins = R && R.words ? Math.max(1, Math.round(R.words / 230)) + ' min' : '';
  return '<h1 class="rt">' + esc(it.t) + '</h1><p class="rm">' + [ICON[it.k] + (it.site ? ' ' + it.site : ''), it.by, day(it.d), mins].filter(x => x && x.trim()).map(esc).join(' · ') + '</p>';
}
// where you are: the first piece of the text on the screen (the page around scrolls, not this one)
function track(blocks, toP) {
  if (R.io) R.io.disconnect();
  R.blocks = blocks; R.seen = new Set();
  if (!blocks.length) return;
  R.io = new IntersectionObserver(es => {
    for (const e of es) { const i = +e.target.dataset.b; e.isIntersecting ? R.seen.add(i) : R.seen.delete(i); }
    if (!R.seen.size) return;
    const top = Math.min(...R.seen), last = Math.max(...R.seen);
    R.now = toP(top, last === blocks.length - 1);
    if (R.onAt) R.onAt(top);
  });
  blocks.forEach((b, i) => { b.dataset.b = i; R.io.observe(b); });
}
function goBlock(i) {
  const b = R.blocks[Math.max(0, Math.min(R.blocks.length - 1, i))];
  if (b) b.scrollIntoView({ block: 'start' });
}
function savePos() {
  if (!R || R.now === undefined || R.now === R.it.p) return;
  const p = Math.round(R.now * 1000) / 1000;
  change(R.it.id, x => { x.p = p; });
}
document.addEventListener('visibilitychange', () => { if (document.visibilityState === 'hidden') savePos(); });
setInterval(savePos, 20000);

function flowBlocks(root) {                       // the pieces of a text: its paragraphs, pictures, titles...
  const out = [];
  const walk = n => { for (const c of n.children) { if (out.length > 4000) return; if (/^(DIV|SECTION|ARTICLE|HEADER|FOOTER|MAIN)$/.test(c.tagName) && c.children.length && !c.classList.contains('msg')) walk(c); else out.push(c); } };
  walk(root);
  return out;
}
function showFlow(it, frag) {
  const art = document.createElement('div');
  art.appendChild(frag);
  R.words = (art.textContent.match(/\S+/g) || []).length;
  rd.innerHTML = head(it);
  rd.appendChild(art);
  const blocks = flowBlocks(art);
  track(blocks, (top, end) => end ? 1 : top / blocks.length);
  if (it.p > 0.01 && it.p < 0.999) setTimeout(() => goBlock(Math.round(it.p * blocks.length)), 60);
}
async function openItem(id) {
  const it = byId(id); if (!it) return;
  closeReader(true);
  R = { it };
  $('shelf').hidden = true; $('reader').hidden = false; $('info').hidden = true; $('link').hidden = true;
  ['chapT', 'chapB', 'zoomT'].forEach(k => $(k).hidden = true);
  rd.className = ''; applyPrefs();
  rd.innerHTML = '<div class="empty">Opening…</div>';
  $('rFav').textContent = it.fav ? '★' : '☆'; $('rFav').classList.toggle('on', !!it.fav);
  $('doneB').textContent = it.st === 2 ? '↩ Not read' : '✅ Read';
  $('reader').scrollIntoView({ block: 'start' });
  board({ t: it.t, k: it.k });
  change(it.id, x => { x.o = Date.now(); if (!x.st) x.st = 1; });
  const mine = R;
  try {
    const blob = await qa.fs.get(it.f);
    if (R !== mine) return;
    R.blob = blob;
    const e = extOf(it.f);
    if (/^html?$|^xhtml$/.test(e)) {
      const text = await blob.text();
      const st = readStored(text);
      if (st.meta.kind) showFlow(it, clean(st.root, { base: st.meta.source }));
      else showFlow(it, html2frag((await pageToItem({ html: text, base: '' }, false)).body));
    } else if (e === 'mhtml' || e === 'mht' || e === 'webarchive') {
      const u8 = new Uint8Array(await blob.arrayBuffer());
      const info = await pageToItem(e === 'webarchive' ? parseWebarchive(u8) : parseMhtml(u8), false);
      showFlow(it, html2frag(info.body));
    } else if (e === 'md' || e === 'markdown') showFlow(it, html2frag(md(await blob.text())));
    else if (e === 'txt') showFlow(it, html2frag(textToHTML(await blob.text())));
    else if (e === 'pdf') await showPdf(it, blob);
    else if (e === 'epub') await showBook(it, blob);
    else if (it.k === 'image') {
      const u = URL.createObjectURL(blob);
      R.urls = [u];
      rd.innerHTML = head(it) + '<img class="pic" alt="">';
      rd.querySelector('img').src = u;
    } else {
      rd.innerHTML = head(it) + '<div class="empty">' + ICON.file + ' ' + esc(baseName(it.f)) + ' · ' + size(blob.size) + '<br><br>This file can\'t be shown here: download it to open it with an app of this device.</div>' +
        '<div class="btns"><button class="btn pri" id="dlHere">⬇ Download</button></div>';
      $('dlHere').onclick = download;
    }
  } catch (e) {
    if (R === mine) rd.innerHTML = head(it) + '<div class="empty">Can\'t open it: ' + esc(errMsg(e)) + '</div>';
  }
}
async function showPdf(it, blob) {
  const mine = R;
  const doc = await openPdf(new Uint8Array(await blob.arrayBuffer()));
  if (R !== mine) { pdfClose(doc); return; }
  R.close = () => pdfClose(doc);
  R.zoom = 1;
  const n = doc.numPages, p1 = (await doc.getPage(1)).getViewport({ scale: 1 });
  rd.className = 'pdf';
  rd.innerHTML = '';
  $('zoomT').hidden = false; $('zV').textContent = '100%';
  const pages = [];
  for (let i = 1; i <= n; i++) {
    const d = document.createElement('div');
    d.className = 'pg';
    d.style.width = '100%';
    d.style.aspectRatio = p1.width + ' / ' + p1.height;
    d.innerHTML = '<span>' + i + '</span>';
    rd.appendChild(d);
    pages.push(d);
  }
  const drawn = new Map();
  const draw = async (d, i) => {
    const w = Math.min(4000, Math.round(d.clientWidth * Math.min(2, devicePixelRatio || 1)));
    if (drawn.get(i) === w) return;
    drawn.set(i, w);
    try {
      const c = await pageCanvas(doc, i + 1, w);
      if (R !== mine || drawn.get(i) !== w) return;
      d.style.aspectRatio = c.width + ' / ' + c.height;
      d.querySelector('canvas') && d.querySelector('canvas').remove();
      d.prepend(c);
    } catch (e) { drawn.delete(i); }
  };
  const near = new IntersectionObserver(es => es.forEach(e => {
    const i = pages.indexOf(e.target);
    if (e.isIntersecting) draw(e.target, i);
    else if (drawn.has(i) && Math.abs(i - (R.page || 0)) > 6) { drawn.delete(i); const c = e.target.querySelector('canvas'); if (c) { c.width = 0; c.remove(); } }   // far away: the memory back
  }), { rootMargin: '1200px 0px' });
  pages.forEach(p => near.observe(p));
  const oldClose = R.close;
  R.close = () => { near.disconnect(); oldClose(); };
  R.redraw = () => pages.forEach((p, i) => { if (drawn.has(i)) { drawn.delete(i); draw(p, i); } });
  R.onAt = top => { R.page = top; $('pgN').textContent = (top + 1) + ' / ' + n; };
  track(pages, (top, end) => end && n === 1 ? 1 : top / n);
  $('pgN').textContent = '1 / ' + n;
  if (it.p > 0 && it.p < 1) setTimeout(() => goBlock(Math.round(it.p * n)), 80);
}
function setZoom(z) {
  if (!R || !R.redraw) return;
  R.zoom = Math.max(1, Math.min(4, z));
  $('zV').textContent = Math.round(R.zoom * 100) + '%';
  rd.querySelectorAll('.pg').forEach(p => p.style.width = (R.zoom * 100) + '%');
  const at = R.page || 0;
  R.redraw();
  setTimeout(() => goBlock(at), 30);
}
$('zM').onclick = () => setZoom((R && R.zoom || 1) - 0.5);
$('zP').onclick = () => setZoom((R && R.zoom || 1) + 0.5);
async function showBook(it, blob) {
  const mine = R;
  const book = await epubOpen(blob);
  if (R !== mine) return;
  const urls = new Map();
  R.book = book;
  R.close = () => urls.forEach(u => URL.revokeObjectURL(u));
  const n = book.spine.length;
  if (!n) throw new Error('this book has no chapters');
  const names = book.spine.map((p, i) => { const t = book.toc.find(x => x.h.split('#')[0] === p); return t ? t.t : 'Part ' + (i + 1); });
  $('cSel').innerHTML = names.map((t, i) => '<option value="' + i + '">' + esc(t.slice(0, 80)) + '</option>').join('');
  $('chapT').hidden = $('chapB').hidden = false;
  R.chap = async (i, at, frag) => {
    i = Math.max(0, Math.min(n - 1, i));
    const f = await epubChapter(book, i, urls);
    if (R !== mine) return;
    R.ci = i;
    $('cSel').value = i; $('cPrev').disabled = $('bPrev').disabled = i === 0; $('cNext').disabled = $('bNext').disabled = i === n - 1;
    const art = document.createElement('div');
    art.appendChild(f);
    rd.innerHTML = i === 0 ? head(it) : '';
    rd.appendChild(art);
    const blocks = flowBlocks(art);
    track(blocks, (top, end) => (i + (end ? 0.999 : top / Math.max(1, blocks.length))) / n);
    R.now = i / n;
    if (frag) { const el = art.querySelector('[id="x-' + CSS.escape(frag) + '"]'); if (el) { setTimeout(() => el.scrollIntoView({ block: 'start' }), 40); return; } }
    if (at > 0) setTimeout(() => goBlock(Math.round(at * blocks.length)), 60);
    else $('reader').scrollIntoView({ block: 'start' });
  };
  const p = it.p > 0 && it.p < 1 ? it.p * n : 0;
  await R.chap(Math.floor(p), p - Math.floor(p));
}
const chapGo = d => { if (R && R.chap) { savePos(); R.chap(R.ci + d, 0); } };
$('cPrev').onclick = $('bPrev').onclick = () => chapGo(-1);
$('cNext').onclick = $('bNext').onclick = () => chapGo(1);
$('cSel').onchange = () => { if (R && R.chap) R.chap(+$('cSel').value, 0); };
rd.addEventListener('click', e => {
  const a = e.target.closest('a'); if (!a) return;
  const h = a.getAttribute('href') || '';
  e.preventDefault();
  let m;
  if ((m = /^#ch(\d+)(?::(.*))?$/.exec(h)) && R && R.chap) { R.chap(+m[1], 0, m[2]); return; }
  if (h.startsWith('#x-')) { const el = rd.querySelector('[id="' + CSS.escape(h.slice(1)) + '"]'); if (el) el.scrollIntoView({ block: 'start' }); return; }
  if (/^(https?|mailto):/.test(h)) {          // the app can't open other sites: the address, to copy
    $('link').hidden = false;
    $('link').innerHTML = '🔗 <b>Link</b> (copy it into the browser):<br><span style="user-select:all"></span>';
    $('link').lastChild.textContent = h;
    $('link').scrollIntoView({ block: 'nearest', behavior: 'smooth' });
  }
});
function closeReader(quiet) {
  if (!R) return;
  savePos();
  if (R.io) R.io.disconnect();
  try { R.close && R.close(); } catch (e) {}
  (R.urls || []).forEach(u => URL.revokeObjectURL(u));
  const id = R.it.id;
  R = null;
  rd.innerHTML = '';
  if (quiet) return;
  $('reader').hidden = true; $('shelf').hidden = false;
  board();
  render();
  const row = document.querySelector('.it[data-id="' + id + '"]');
  (row || $('shelf')).scrollIntoView({ block: 'center' });
}
$('back').onclick = $('back2').onclick = () => closeReader();
$('rFav').onclick = () => { if (!R) return; change(R.it.id, x => x.fav = x.fav ? 0 : 1); $('rFav').textContent = R.it.fav ? '★' : '☆'; $('rFav').classList.toggle('on', !!R.it.fav); };
$('doneB').onclick = () => {
  if (!R) return;
  const done = R.it.st !== 2;
  change(R.it.id, x => { x.st = done ? 2 : 1; if (done) x.p = 1; });
  R.now = done ? 1 : R.now;
  $('doneB').textContent = done ? '↩ Not read' : '✅ Read';
  if (done) { toast('Marked as read'); closeReader(); }
};
$('fsM').onclick = () => { const p = prefs(); if (R && R.redraw) setZoom(R.zoom - 0.5); else setPref('fs', Math.max(13, p.fs - 1.5)); };
$('fsP').onclick = () => { const p = prefs(); if (R && R.redraw) setZoom(R.zoom + 0.5); else setPref('fs', Math.min(34, p.fs + 1.5)); };
$('theme').onclick = () => { const t = ['dark', 'sepia', 'light'], p = prefs(); setPref('th', t[(t.indexOf(p.th) + 1) % 3]); };
$('eFont').onchange = () => setPref('font', $('eFont').value);
$('infoB').onclick = () => {
  if (!R) return;
  const it = R.it, box = $('info');
  box.hidden = !box.hidden;
  if (box.hidden) return;
  $('eTitle').value = it.t;
  $('eDate').value = it.d ? new Date(it.d).toISOString().slice(0, 10) : '';
  $('eTags').value = (it.tags || []).join(', ');
  const all = {}; IDX.items.forEach(x => (x.tags || []).forEach(t => all[t] = (all[t] || 0) + 1));
  $('eTagHint').innerHTML = Object.keys(all).sort((a, b) => all[b] - all[a]).slice(0, 30).map(t => '<button class="chip" data-t="' + esc(t) + '">+ ' + esc(t) + '</button>').join('');
  $('eKv').innerHTML = '📁 ' + esc(it.f) + '<br>' + size(it.s || (R.blob && R.blob.size) || 0) + ' · saved ' + day(it.a) + (it.o ? ' · opened ' + day(it.o) : '') +
    (it.src ? '<br>🔗 <span style="user-select:all"></span>' : '');
  if (it.src) $('eKv').lastChild.textContent = it.src;
  $('eDel').textContent = '🗑 Delete'; delArmed = false;
  box.scrollIntoView({ block: 'nearest', behavior: 'smooth' });
};
$('eTagHint').onclick = e => {
  const b = e.target.closest('[data-t]'); if (!b) return;
  const l = tagsIn($('eTags').value); if (!l.includes(b.dataset.t)) l.push(b.dataset.t);
  $('eTags').value = l.join(', ');
};
$('eSave').onclick = () => {
  if (!R) return;
  const t = $('eTitle').value.trim() || R.it.t, d = Date.parse($('eDate').value) || 0, tags = tagsIn($('eTags').value);
  change(R.it.id, x => { x.t = t; x.d = d; x.tags = tags; }).then(() => toast('Saved'));
  const h = rd.querySelector('h1.rt'); if (h) h.textContent = t;
  $('info').hidden = true;
};
async function download() {
  if (!R || !R.blob) return;
  try { const r = await qa.download(baseName(R.it.f), R.blob); toast('Downloaded: ' + (r && r.name || baseName(R.it.f))); } catch (e) { toast('Not downloaded: ' + errMsg(e), true); }
}
$('eDl').onclick = download;
$('eDir').onclick = () => { if (R) qa.openFolder(R.it.f.slice(0, R.it.f.lastIndexOf('/'))); };
let delArmed = false;
$('eDel').onclick = async () => {
  if (!R) return;
  if (!delArmed) { delArmed = true; $('eDel').textContent = 'Tap again to delete'; return; }
  const it = R.it;
  try {
    await qa.fs.rm(it.f).catch(e => { if (!/no such/i.test(errMsg(e))) throw e; });
    if (it.c) qa.fs.rm(COVERS + '/' + it.id + '.jpg').catch(() => {});
    await mutate(c => { c.items = c.items.filter(x => x.id !== it.id); });
    toast('Deleted');
    R.now = undefined;
    closeReader();
  } catch (e) { toast('Not deleted: ' + errMsg(e), true); }
};

// ---------- start ----------
(async () => {
  try {
    const i = await readIndex();
    if (i) IDX = i;
    loaded = true;
    render();
    await rescan(false);
  } catch (e) {
    loaded = true;
    render();
    $('sum').textContent = 'Can\'t read the microSD: ' + errMsg(e);
  }
})();
