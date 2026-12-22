// PDF Tools, the page: scan with the camera, compress, merge, choose pages, pictures or text to PDF, PDF to Word or
// Excel (with OCR for scans). Everything runs on the phone or PC that opened it (pdf-lib,
// PDF.js, MozJPEG and Tesseract in Workers); the board
// only keeps the settings and the totals, and shows the last result on its screen.
// Copyright 2026 Zapirio. Licensed under the Apache License, Version 2.0.
'use strict';
const BASE = new URL('f/', location.href).href;
const $ = id => document.getElementById(id);
const { PDFDocument, PDFName, PDFRawStream, PDFRef, PDFArray, PDFNumber } = PDFLib;
const N = n => PDFName.of(n);
const kb = n => n < 1024 * 1024 ? Math.max(1, Math.round(n / 1024)) + ' KB' : (n / 1048576).toFixed(n < 10485760 ? 2 : 1) + ' MB';
const plural = (n, w) => n + ' ' + w + (n === 1 ? '' : 's');
const baseName = n => n.replace(/\.[^.]+$/, '');
const sleep = ms => new Promise(r => setTimeout(r, ms));

let S = { tab: 'zip', slook: 'auto', ssize: 'a4', ofmt: 'docx', obreaks: true, osheets: false, oocr: true, olang: 'ita+eng', lvl: 'mid', scan: false, keep: 'keep', size: 'a4', margin: 'small', pics: 'same', font: 11, toB: false, folder: '/PDF Tools', what: 'pics' };
const cPages = [];                              // Scan: the pages, and how many are being made
let cBusy = 0;

// ---------------------------------------------------------------- helpers: encoder, PDF.js, saving
let ENC = null;
function encoder() {
  if (ENC) return ENC;
  const main = { run: async (fn, arg) => (await import(BASE + 'pdfenc.js'))[fn](arg) };
  try {
    const src = `let E;onmessage=async e=>{const m=e.data;try{E||=await import(m.base+'pdfenc.js');const r=await E[m.fn](m.arg);
const b=r instanceof Uint8Array?r:r&&r.out;postMessage({id:m.id,r},b?[b.buffer]:[])}catch(x){postMessage({id:m.id,err:String(x&&x.message||x)})}}`;
    const w = new Worker(URL.createObjectURL(new Blob([src], { type: 'text/javascript' })));   // classic: module Workers made from a blob don't start in the app's sandbox
    const wait = new Map();
    let id = 0, ok = false;
    w.onmessage = e => { const p = wait.get(e.data.id); if (!p) return; wait.delete(e.data.id); if (e.data.err === undefined) ok = true; e.data.err !== undefined ? p[1](new Error(e.data.err)) : p[0](e.data.r); };
    w.onerror = e => { e.preventDefault && e.preventDefault(); for (const p of wait.values()) p[1](new Error('out of memory on this device')); wait.clear(); w.terminate(); ENC = null; };
    const run = (fn, arg, tr) => new Promise((y, n) => { const i = ++id; wait.set(i, [y, n]); w.postMessage({ id: i, fn, arg, base: BASE }, tr || []); });
    // the first job tells whether module workers work here; if not, the page does the work
    ENC = { run: async (fn, arg, tr) => { if (ok) return run(fn, arg, tr); try { return await run(fn, arg); } catch (e) { if (ok || /memory/.test(e.message)) throw e; ENC = main; return main.run(fn, arg); } } };
  } catch (e) { ENC = main; }
  return ENC;
}
let PJ = null;
// PDF.js's own Worker: a classic one that imports it (in the app's sandbox, module Workers made
// from a blob don't start). It is given to PDF.js once it says "ready" (a message sent to it
// before would be lost); if it can't start, PDF.js does the work on this page.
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
async function openView(bytes, fonts) {      // PDF.js: to see and draw the pages (fonts: their names too, for To Office)
  const m = await pdfjs();
  try { return await m.getDocument({ data: bytes.slice(), wasmUrl: BASE, isEvalSupported: false, useSystemFonts: true, fontExtraProperties: !!fonts }).promise; }
  catch (e) { throw new Error(e && e.name === 'PasswordException' ? 'this PDF has a password: it can\'t be opened here' : 'can\'t read this PDF: ' + (e && e.message || e)); }
}
const closeView = v => { try { v && (v.loadingTask ? v.loadingTask.destroy() : v.destroy && v.destroy()); } catch (e) {} };
async function openEdit(bytes) {             // pdf-lib: to change it
  try { return await PDFDocument.load(bytes, { updateMetadata: false }); }
  catch (e) {
    if (/encrypt/i.test(e && e.message)) throw new Error('this PDF is protected (encrypted): it can\'t be changed here');
    throw new Error('can\'t read this PDF: ' + (e && e.message || e));
  }
}
async function render(page, scale) {          // a page into a canvas
  const vp = page.getViewport({ scale }), cv = document.createElement('canvas');
  cv.width = Math.max(1, Math.floor(vp.width)); cv.height = Math.max(1, Math.floor(vp.height));
  const g = cv.getContext('2d'); g.fillStyle = '#fff'; g.fillRect(0, 0, cv.width, cv.height);
  await page.render({ canvas: cv, viewport: vp }).promise;
  return cv;
}
async function saveFile(name, bytes) {       // -> where it went
  const blob = bytes instanceof Blob ? bytes : new Blob([bytes], { type: 'application/pdf' });
  if (S.toB) {
    const dir = S.folder === '/' ? '' : S.folder, data = new Uint8Array(await blob.arrayBuffer());
    for (let i = 1; i < 50; i++) {
      const p = dir + '/' + (i === 1 ? name : name.replace(/(\.[^.]+)?$/, ` (${i})$1`));
      try { await qa.fs.put(p, data, false); return 'on the QuasiPC: ' + p; } catch (e) { if (!/exists/i.test(e.message)) throw e; }
    }
    throw new Error('too many files with this name');
  }
  if (!qa.download) throw new Error('This QuasiOS can\'t save on this device yet: update it (Firmware Update), or turn on "Save on the QuasiPC" in Settings below');
  const r = await qa.download(name, blob);
  return r.where ? 'in ' + r.where + ': ' + r.name : 'in Downloads: ' + r.name;
}
const told = (k, a, b, n) => qa.post('/done', '', { k, n: n || 0, a: Math.round(a / 1024), b: Math.round(b / 1024) }).then(r => totals(r.stats)).catch(() => {});
function totals(s) { if (s && s.jobs) $('tot').textContent = `So far: ${plural(s.jobs, 'PDF')} made` + (s.saved ? `, ${kb(s.saved * 1024)} saved by compressing.` : '.'); }

// progress and results
let busy = false, stopNow = false;
function begin(t) { busy = true; stopNow = false; $('run').classList.remove('hide'); $('runT').textContent = t; $('runN').textContent = ''; $('bar').style.width = '0'; $('res').textContent = ''; $('stop').classList.remove('hide'); document.querySelectorAll('.go').forEach(b => b.disabled = true); }
function step(f, txt) { $('bar').style.width = Math.round(100 * Math.min(1, f)) + '%'; if (txt != null) $('runN').textContent = txt; }
function end(t) { busy = false; $('runT').textContent = t; $('bar').style.width = '100%'; $('stop').classList.add('hide'); document.querySelectorAll('.go').forEach(b => b.disabled = false); counts(); }
function line(name, cls, txt) {
  const d = document.createElement('div'); d.innerHTML = '<span class="n"></span><span></span>';
  d.firstChild.textContent = name; d.lastChild.className = cls; d.lastChild.textContent = txt; $('res').appendChild(d);
}
$('stop').onclick = () => { stopNow = true; $('runN').textContent = 'Stopping...'; };
const checkStop = () => { if (stopNow) throw new Error('stopped'); };

// ---------------------------------------------------------------- 1. compress
const LV = { hi: { q: 80, max: 2600, dpi: 200 }, mid: { q: 68, max: 1800, dpi: 150 }, lo: { q: 50, max: 1200, dpi: 100 } };
const KEEP = ['SMask', 'OC', 'Interpolate', 'Metadata', 'Intent', 'StructParent', 'ID'];
async function zpipe(u8, s) { return new Uint8Array(await new Response(new Blob([u8]).stream().pipeThrough(s)).arrayBuffer()); }
const inflate = u8 => zpipe(u8, new DecompressionStream('deflate'));
const deflate = u8 => zpipe(u8, new CompressionStream('deflate'));
// a picture's facts: { w, h, bpc, comps (0: a kind left alone), filters, parms, skip }
function imgInfo(ctx, d) {
  const num = k => { const v = d.lookup(N(k)); return v instanceof PDFNumber ? v.asNumber() : 0; };
  const info = { w: num('Width'), h: num('Height'), bpc: num('BitsPerComponent'), comps: 0, filters: [], parms: null };
  const im = d.lookup(N('ImageMask'));
  if ((im && String(im) === 'true') || d.get(N('Decode')) || d.lookup(N('Mask')) instanceof PDFArray) return info;
  let f = d.lookup(N('Filter'));
  if (f instanceof PDFArray) { for (let i = 0; i < f.size(); i++) info.filters.push(String(ctx.lookup(f.get(i))).slice(1)); }
  else if (f) info.filters.push(String(f).slice(1));
  let p = d.lookup(N('DecodeParms'));
  if (p instanceof PDFArray) p = p.size() ? ctx.lookup(p.get(0)) : null;
  info.parms = p || null;
  const cs = d.lookup(N('ColorSpace'));
  const named = { '/DeviceGray': 1, '/DeviceRGB': 3, '/DeviceCMYK': 4, '/CalGray': 1, '/CalRGB': 3 };
  if (cs instanceof PDFName) info.comps = named[String(cs)] || 0;
  else if (cs instanceof PDFArray && cs.size()) {
    const k = String(ctx.lookup(cs.get(0)));
    if (k === '/ICCBased') { const s = ctx.lookup(cs.get(1)); const n = s && s.dict && s.dict.lookup(N('N')); info.comps = n instanceof PDFNumber ? n.asNumber() : 0; }
    else info.comps = named[k] || 0;
  }
  return info;
}
// PNG predictors (DecodeParms /Predictor 10-15): the rows back as they were
function unpredict(raw, parms, comps, w, h) {
  if (!parms) return raw;
  const g = k => { const v = parms.lookup && parms.lookup(N(k)); return v instanceof PDFNumber ? v.asNumber() : null; };
  const pr = g('Predictor') || 1;
  if (pr === 1) return raw;
  if (pr < 10 || (g('Colors') || 1) !== comps || (g('BitsPerComponent') || 8) !== 8 || (g('Columns') || 1) !== w) return null;
  const row = w * comps, out = new Uint8Array(row * h);
  for (let y = 0; y < h; y++) {
    const t = raw[y * (row + 1)], s = y * (row + 1) + 1, o = y * row;
    if (s + row > raw.length) return null;
    for (let x = 0; x < row; x++) {
      const a = x >= comps ? out[o + x - comps] : 0, b = y ? out[o - row + x] : 0, c = x >= comps && y ? out[o - row + x - comps] : 0, v = raw[s + x];
      out[o + x] = t === 0 ? v : t === 1 ? v + a : t === 2 ? v + b : t === 3 ? v + ((a + b) >> 1) : (() => { const p = a + b - c, pa = Math.abs(p - a), pb = Math.abs(p - b), pc = Math.abs(p - c); return v + (pa <= pb && pa <= pc ? a : pb <= pc ? b : c); })();
    }
  }
  return out;
}
async function compressPdf(bytes, lv, prog) {
  const doc = await openEdit(bytes), ctx = doc.context, enc = encoder();
  const masks = new Set(), list = [];
  for (const [, o] of ctx.enumerateIndirectObjects()) if (o instanceof PDFRawStream) for (const k of ['SMask', 'Mask']) { const v = o.dict.get(N(k)); if (v instanceof PDFRef) masks.add(v.toString()); }
  for (const [ref, o] of ctx.enumerateIndirectObjects())
    if (o instanceof PDFRawStream && o.dict.get(N('Subtype')) === N('Image') && !masks.has(ref.toString())) list.push([ref, o]);
  let pics = 0;
  for (let i = 0; i < list.length; i++) {
    checkStop(); prog(i / Math.max(1, list.length) * 0.9, `picture ${i + 1} of ${list.length}`);
    const [ref, o] = list[i], d = o.dict, f = imgInfo(ctx, d);
    if (!f.comps || !f.w || !f.h) continue;
    let job = null, flate = false;
    if (f.filters.length === 1 && f.filters[0] === 'DCTDecode') job = { bytes: o.contents.slice(), w: f.w, h: f.h };
    else if (f.filters.length === 1 && f.filters[0] === 'FlateDecode' && f.bpc === 8 && (f.comps === 1 || f.comps === 3) && f.w * f.h >= 40000) {
      let raw; try { raw = unpredict(await inflate(o.contents), f.parms, f.comps, f.w, f.h); } catch (e) { raw = null; }
      if (!raw || raw.length < f.w * f.h * f.comps) continue;
      job = { raw: raw.buffer, comps: f.comps, w: f.w, h: f.h }; flate = true;
    }
    if (!job) continue;
    let r;
    try { r = await enc.run('recompress', { ...job, max: lv.max, q: lv.q, gray: f.comps === 1 }, job.raw ? [job.raw] : [job.bytes.buffer]); }
    catch (e) { if (/memory/.test(e.message)) throw e; continue; }   // a picture the browser can't open: left as it is
    if (r.out.length >= o.contents.length * (flate ? 0.5 : 0.9)) continue;   // not worth it (Flate: lossless drawings stay so)
    const ns = ctx.stream(r.out, { Type: 'XObject', Subtype: 'Image', Width: r.w, Height: r.h, ColorSpace: f.comps === 1 ? 'DeviceGray' : 'DeviceRGB', BitsPerComponent: 8, Filter: 'DCTDecode' });
    for (const k of KEEP) { const v = d.get(N(k)); if (v) ns.dict.set(N(k), v); }
    ctx.assign(ref, ns); pics++;
    await sleep(0);
  }
  // streams kept uncompressed (pages' contents, fonts): zipped
  prog(0.92, 'the rest');
  for (const [ref, o] of ctx.enumerateIndirectObjects()) {
    if (!(o instanceof PDFRawStream) || o.dict.get(N('Filter')) || o.contents.length < 512) continue;
    const t = o.dict.get(N('Type'));
    if (t === N('Metadata') || t === N('XRef')) continue;
    const z = await deflate(o.contents);
    if (z.length < o.contents.length * 0.9) { o.dict.set(N('Filter'), N('FlateDecode')); ctx.assign(ref, PDFRawStream.of(o.dict, z)); }
  }
  checkStop(); prog(0.97, 'saving');
  return { out: await doc.save({ useObjectStreams: true }), pics };
}
// scans: every page one JPEG picture (the text can no longer be selected)
async function rasterPdf(bytes, lv, prog) {
  const pj = await openView(bytes), out = await PDFDocument.create(), enc = encoder();
  try {
    for (let p = 1; p <= pj.numPages; p++) {
      checkStop(); prog((p - 1) / pj.numPages, `page ${p} of ${pj.numPages}`);
      const page = await pj.getPage(p), v1 = page.getViewport({ scale: 1 });
      const scale = Math.min(lv.dpi / 72, 3000 / Math.max(v1.width, v1.height));
      const cv = await render(page, scale), g = cv.getContext('2d'), id = g.getImageData(0, 0, cv.width, cv.height), d = id.data;
      let col = 0, n = 0;
      for (let i = 0; i < d.length; i += 4 * 97) { n++; if (Math.abs(d[i] - d[i + 1]) > 12 || Math.abs(d[i + 1] - d[i + 2]) > 12) col++; }
      const jpg = await enc.run('encodePx', { px: d.buffer, w: cv.width, h: cv.height, q: lv.q, gray: col < n * 0.004 }, [d.buffer]);
      cv.width = cv.height = 0; page.cleanup();
      const img = await out.embedJpg(jpg), pg = out.addPage([v1.width, v1.height]);
      pg.drawImage(img, { x: 0, y: 0, width: v1.width, height: v1.height });
    }
  } finally { closeView(pj); }
  prog(0.97, 'saving');
  return { out: await out.save({ useObjectStreams: true }), pics: pj.numPages };
}
async function goCompress() {
  const fs = [...$('zFiles').files]; if (!fs.length) return;
  begin('Compressing...');
  let before = 0, after = 0, ok = 0;
  try {
    for (let i = 0; i < fs.length; i++) {
      const f = fs[i];
      try {
        const b = new Uint8Array(await f.arrayBuffer()), lv = LV[S.lvl];
        const prog = (x, t) => step((i + x) / fs.length, f.name + ': ' + t);
        const r = await (S.scan ? rasterPdf : compressPdf)(b, lv, prog);
        if (r.out.length >= b.length * 0.97) { line(f.name, 'k', 'already small: nothing saved (' + kb(b.length) + ')'); continue; }
        const w = await saveFile(baseName(f.name) + '-compressed.pdf', r.out);
        before += b.length; after += r.out.length; ok++;
        line(f.name, 'g', `${kb(b.length)} → ${kb(r.out.length)} −${Math.round(100 - 100 * r.out.length / b.length)}%`);
        line('', 'k', 'saved ' + w);
        told('zip', r.out.length, b.length);
      } catch (e) { line(f.name, 'e', e.message || String(e)); if (e.message === 'stopped') break; }
    }
  } finally { end(ok ? `${plural(ok, 'PDF')} compressed: ${kb(before - after)} saved` : 'Done'); }
}

// ---------------------------------------------------------------- lists of files (merge, pictures)
function fileList(box, items, onChange) {
  const draw = () => {
    box.textContent = '';
    items.forEach((f, i) => {
      const d = document.createElement('div'); d.className = 'it';
      d.innerHTML = '<span class="n"></span><span class="s"></span><button class="mini" title="Up">▲</button><button class="mini" title="Down">▼</button><button class="mini" title="Remove">✕</button>';
      d.querySelector('.n').textContent = (i + 1) + '. ' + f.name; d.querySelector('.s').textContent = kb(f.size);
      const [up, dn, rm] = d.querySelectorAll('button');
      up.disabled = !i; dn.disabled = i === items.length - 1;
      up.onclick = () => { [items[i - 1], items[i]] = [items[i], items[i - 1]]; draw(); };
      dn.onclick = () => { [items[i + 1], items[i]] = [items[i], items[i + 1]]; draw(); };
      rm.onclick = () => { items.splice(i, 1); draw(); };
      box.appendChild(d);
    });
    if (!items.length) box.innerHTML = '<div class="empty">Nothing chosen yet</div>';
    onChange();
  };
  draw();
  return draw;
}

// ---------------------------------------------------------------- pictures onto pages
const PAGES = { a4: [595.28, 841.89], letter: [612, 792] }, MARGIN = { none: 0, small: 18, normal: 36 };
const kindOf = b => b[0] === 0xFF && b[1] === 0xD8 ? 'jpeg' : b[0] === 0x89 && b[1] === 0x50 && b[2] === 0x4E ? 'png' : '';
function exifTurn(b) {                          // a JPEG's EXIF orientation (1: as it is)
  let p = 2;
  while (p + 4 < b.length && b[p] === 0xFF) {
    const m = b[p + 1], len = b[p + 2] << 8 | b[p + 3];
    if (m === 0xE1 && b[p + 4] === 0x45 && b[p + 5] === 0x78) {
      const t = p + 10, le = b[t] === 0x49, r16 = o => le ? b[o] | b[o + 1] << 8 : b[o] << 8 | b[o + 1], r32 = o => le ? (b[o] | b[o + 1] << 8 | b[o + 2] << 16 | b[o + 3] << 24) >>> 0 : (b[o] << 24 | b[o + 1] << 16 | b[o + 2] << 8 | b[o + 3]) >>> 0;
      const ifd = t + r32(t + 4), n = r16(ifd);
      for (let i = 0; i < n; i++) if (r16(ifd + 2 + i * 12) === 0x112) return r16(ifd + 2 + i * 12 + 8);
      return 1;
    }
    if (m === 0xDA) break;
    p += 2 + len;
  }
  return 1;
}
async function addPicture(doc, file, opt) {
  const b = new Uint8Array(await file.arrayBuffer()), k = kindOf(b);
  let img;
  if (opt.pics === 'same' && k === 'jpeg' && exifTurn(b) === 1) img = await doc.embedJpg(b);
  else if (opt.pics === 'same' && k === 'png') img = await doc.embedPng(b);
  else {                                        // turned, other kinds, or "smaller": through a canvas
    let bmp;
    try { bmp = await createImageBitmap(new Blob([b])); } catch (e) { throw new Error('can\'t open this picture (JPEG, PNG, WebP, GIF, BMP)'); }
    const max = opt.pics === 'small' ? 2000 : 6000, s = Math.min(1, max / Math.max(bmp.width, bmp.height));
    const cv = document.createElement('canvas'); cv.width = Math.max(1, Math.round(bmp.width * s)); cv.height = Math.max(1, Math.round(bmp.height * s));
    const g = cv.getContext('2d'); g.fillStyle = '#fff'; g.fillRect(0, 0, cv.width, cv.height); g.drawImage(bmp, 0, 0, cv.width, cv.height); bmp.close && bmp.close();
    const d = g.getImageData(0, 0, cv.width, cv.height).data;
    const jpg = await encoder().run('encodePx', { px: d.buffer, w: cv.width, h: cv.height, q: opt.pics === 'small' ? 72 : 90, gray: false }, [d.buffer]);
    cv.width = cv.height = 0;
    img = await doc.embedJpg(jpg);
  }
  const m = MARGIN[opt.margin] || 0;
  let W, H;
  if (opt.size === 'pic') { W = img.width * 0.75 + 2 * m; H = img.height * 0.75 + 2 * m; }   // 96 dpi
  else { [W, H] = PAGES[opt.size] || PAGES.a4; if (img.width > img.height) [W, H] = [H, W]; }
  const s = Math.min((W - 2 * m) / img.width, (H - 2 * m) / img.height), w = img.width * s, h = img.height * s;
  doc.addPage([W, H]).drawImage(img, { x: (W - w) / 2, y: (H - h) / 2, width: w, height: h });
}
const isPdf = f => /\.pdf$/i.test(f.name) || f.type === 'application/pdf';

// ---------------------------------------------------------------- 2. merge
const mItems = [];
const mDraw = fileList($('mList'), mItems, () => { $('mGo').disabled = busy || mItems.length < 2; $('mGo').textContent = mItems.length < 2 ? 'Choose at least 2 files' : '➕ Join ' + plural(mItems.length, 'file') + ' into one PDF'; });
$('mPick').onchange = () => { mItems.push(...$('mPick').files); $('mPick').value = ''; mDraw(); };
async function goMerge() {
  begin('Joining...');
  try {
    const out = await PDFDocument.create();
    let pages = 0;
    for (let i = 0; i < mItems.length; i++) {
      checkStop(); const f = mItems[i]; step(i / mItems.length, f.name);
      try {
        if (isPdf(f)) { const src = await openEdit(new Uint8Array(await f.arrayBuffer())); const ps = await out.copyPages(src, src.getPageIndices()); ps.forEach(p => out.addPage(p)); pages += ps.length; }
        else { await addPicture(out, f, { pics: 'same', size: 'a4', margin: 'small' }); pages++; }
      } catch (e) { throw new Error(f.name + ': ' + e.message); }
    }
    step(0.97, 'saving');
    const bytes = await out.save({ useObjectStreams: true });
    const w = await saveFile(baseName(mItems[0].name) + '-merged.pdf', bytes);
    line(plural(pages, 'page'), 'g', kb(bytes.length)); line('', 'k', 'saved ' + w);
    told('merge', bytes.length, 0);
    end('Joined: ' + plural(mItems.length, 'file') + ', ' + plural(pages, 'page'));
  } catch (e) { line('', 'e', e.message || String(e)); end('Not done'); }
}

// ---------------------------------------------------------------- 3. choose pages
let pFile = null, pBytes = null, pView = null, pSel = new Set(), pN = 0;
async function pOpen() {
  const f = $('pPick').files[0]; if (!f) return;
  if (pView) { closeView(pView); pView = null; }
  pFile = f; pSel = new Set(); $('thumbs').textContent = ''; $('pInfo').textContent = 'Opening...'; $('pBox').classList.remove('hide');
  try {
    pBytes = new Uint8Array(await f.arrayBuffer());
    pView = await openView(pBytes); pN = pView.numPages;
    $('pInfo').textContent = f.name + ': ' + plural(pN, 'page') + ', ' + kb(f.size);
    const io = new IntersectionObserver(es => es.forEach(e => { if (e.isIntersecting) { io.unobserve(e.target); thumb(e.target); } }), { rootMargin: '200px' });
    for (let i = 1; i <= pN; i++) {
      const d = document.createElement('div'); d.className = 'th'; d.dataset.p = i; d.innerHTML = '<div class="pic"></div><span>' + i + '</span>';
      d.onclick = () => { pSel.has(i) ? pSel.delete(i) : pSel.add(i); pShow(); };
      $('thumbs').appendChild(d); io.observe(d);
    }
    pShow();
  } catch (e) { $('pInfo').textContent = e.message; pView = null; }
}
let thumbQ = Promise.resolve();
function thumb(d) {
  thumbQ = thumbQ.then(async () => {
    if (!pView || !d.isConnected) return;
    const page = await pView.getPage(+d.dataset.p), v = page.getViewport({ scale: 1 });
    const cv = await render(page, 220 / Math.max(v.width, v.height)); page.cleanup();
    d.firstChild.appendChild(cv);
  }).catch(() => {});
}
function ranges(set) {                         // {1,2,3,7} -> "1-3, 7"
  const a = [...set].sort((x, y) => x - y), r = [];
  for (let i = 0; i < a.length; i++) { let j = i; while (j + 1 < a.length && a[j + 1] === a[j] + 1) j++; r.push(i === j ? '' + a[i] : a[i] + '-' + a[j]); i = j; }
  return r.join(', ');
}
function parseRanges(t, n = pN) {         // "1-3, 7, 10-" -> the set (out of range ignored)
  const s = new Set();
  for (const part of t.split(/[,;\s]+/).filter(x => x)) {
    const m = part.match(/^(\d*)\s*-\s*(\d*)$/) || part.match(/^(\d+)$/);
    if (!m) continue;
    const a = m.length === 3 ? (m[1] ? +m[1] : 1) : +m[1], b = m.length === 3 ? (m[2] ? +m[2] : n) : +m[1];
    for (let i = Math.max(1, a); i <= Math.min(n, b); i++) s.add(i);
  }
  return s;
}
function pShow(fromText) {
  document.querySelectorAll('#thumbs .th').forEach(d => d.classList.toggle('on', pSel.has(+d.dataset.p)));
  if (!fromText) $('pRange').value = ranges(pSel);
  const n = S.keep === 'keep' ? pSel.size : pN - pSel.size;
  $('pGo').disabled = busy || !pView || !pSel.size || n < 1;
  $('pGo').textContent = !pSel.size ? 'Tap the pages, or write them above' : n < 1 ? 'That would leave no page' : '✂️ Save a PDF with ' + plural(n, 'page');
}
$('pPick').onchange = pOpen;
$('pRange').oninput = () => { pSel = parseRanges($('pRange').value, pN); pShow(true); };
$('pAll').onclick = () => { for (let i = 1; i <= pN; i++) pSel.add(i); pShow(); };
$('pNone').onclick = () => { pSel.clear(); pShow(); };
$('pInv').onclick = () => { const s = new Set(); for (let i = 1; i <= pN; i++) if (!pSel.has(i)) s.add(i); pSel = s; pShow(); };
async function goPages() {
  begin('Making the new PDF...');
  try {
    const src = await openEdit(pBytes), out = await PDFDocument.create();
    const keep = []; for (let i = 1; i <= pN; i++) if (pSel.has(i) === (S.keep === 'keep')) keep.push(i - 1);
    step(0.3, plural(keep.length, 'page'));
    (await out.copyPages(src, keep)).forEach(p => out.addPage(p));
    step(0.8, 'saving');
    const bytes = await out.save({ useObjectStreams: true });
    const w = await saveFile(baseName(pFile.name) + '-pages.pdf', bytes);
    line(plural(keep.length, 'page') + ' (' + ranges(new Set(keep.map(i => i + 1))) + ')', 'g', kb(bytes.length)); line('', 'k', 'saved ' + w);
    told('pages', bytes.length, 0);
    end('Saved');
  } catch (e) { line('', 'e', e.message || String(e)); end('Not done'); }
}

// ---------------------------------------------------------------- 4. pictures or text to PDF
const tItems = [];
const tDraw = fileList($('tList'), tItems, () => counts());
$('tPick').onchange = () => { tItems.push(...$('tPick').files); $('tPick').value = ''; tDraw(); };
$('tTxtFile').onchange = async () => { const f = $('tTxtFile').files[0]; if (f) { $('tText').value = await f.text(); $('tTxtFile').value = ''; counts(); } };
$('tText').oninput = () => counts();
let fontBytes = null;
async function loadFontkit() {
  if (!window.fontkit) await new Promise((y, n) => { const s = document.createElement('script'); s.src = BASE + 'fontkit.min.js'; s.onload = y; s.onerror = () => n(new Error('can\'t load the font tools')); document.head.appendChild(s); });
  if (!fontBytes) { const r = await fetch(BASE + 'DejaVuSans.ttf'); if (!r.ok) throw new Error('can\'t load the font'); fontBytes = new Uint8Array(await r.arrayBuffer()); }
  return window.fontkit;
}
async function textPdf(text, opt) {
  const doc = await PDFDocument.create();
  doc.registerFontkit(await loadFontkit());
  const font = await doc.embedFont(fontBytes, { subset: true });
  const [W, H] = PAGES[opt.size] || PAGES.a4, m = Math.max(36, MARGIN[opt.margin] * 2), size = +opt.font || 11, lh = size * 1.4, maxW = W - 2 * m;
  const width = t => font.widthOfTextAtSize(t, size);
  text = text.replace(/\r\n?/g, '\n').replace(/\t/g, '    ').replace(/[\u0000-\u0009\u000B-\u001F\u007F]/g, '');
  let page = null, y = 0;
  const put = t => { if (!page || y < m) { page = doc.addPage([W, H]); y = H - m - size; } if (t) page.drawText(t, { x: m, y, size, font }); y -= lh; };
  for (const para of text.split('\n')) {
    if (!para.trim()) { put(''); continue; }
    let cur = '';
    for (const word of para.split(/(\s+)/)) {
      if (!word) continue;
      const tryLine = cur + word;
      if (width(tryLine) <= maxW) { cur = tryLine; continue; }
      if (cur.trim()) put(cur.replace(/\s+$/, ''));
      cur = word.trimStart();
      while (width(cur) > maxW) {               // a word longer than the line: cut it
        let k = cur.length; while (k > 1 && width(cur.slice(0, k)) > maxW) k--;
        put(cur.slice(0, k)); cur = cur.slice(k);
      }
    }
    put(cur.replace(/\s+$/, ''));
  }
  if (!page) doc.addPage([W, H]);
  return doc.save({ useObjectStreams: true });
}
async function goToPdf() {
  begin('Making the PDF...');
  try {
    const opt = { size: S.size, margin: S.margin, pics: S.pics, font: S.font };
    let bytes, name;
    if (S.what === 'pics') {
      const doc = await PDFDocument.create();
      for (let i = 0; i < tItems.length; i++) { checkStop(); step(i / tItems.length, tItems[i].name); try { await addPicture(doc, tItems[i], opt); } catch (e) { throw new Error(tItems[i].name + ': ' + e.message); } }
      step(0.95, 'saving');
      bytes = await doc.save({ useObjectStreams: true }); name = baseName(tItems[0].name) + '.pdf';
    } else {
      step(0.3, 'the font'); bytes = await textPdf($('tText').value, opt);
      name = ($('tText').value.trim().split('\n')[0].replace(/[\\/:*?"<>|]/g, '').slice(0, 40).trim() || 'text') + '.pdf';
    }
    const w = await saveFile(name, bytes);
    line(name, 'g', kb(bytes.length)); line('', 'k', 'saved ' + w);
    told('topdf', bytes.length, 0);
    end('PDF made');
  } catch (e) { line('', 'e', e.message || String(e)); end('Not done'); }
}

// ---------------------------------------------------------------- OCR: reading scanned pages
// Tesseract.js (LSTM only) in a Worker. Its files are the app's: the engine (with SIMD if the
// browser has it) and the Italian and English models (ocr-ita.bin, ocr-eng.bin: gzipped
// traineddata). The worker asks for "lang/eng.traineddata.gz": a small fetch wrapper turns
// that into ocr-eng.bin. The engine is kept for the next PDF (same languages).
let OCR = null, OCRL = '', OCRP = null;
const LANGS = { 'ita+eng': ['ita', 'eng'], ita: ['ita'], eng: ['eng'] };
async function ocrEngine(prog) {
  const langs = LANGS[S.olang] || LANGS['ita+eng'], key = langs.join('+');
  if (OCR && OCRL === key) return OCR;
  if (OCR) { try { await OCR.terminate(); } catch (e) {} OCR = null; }
  prog(0.01, 'loading the OCR (the first time can take a while)');
  if (!window.Tesseract) await new Promise((y, n) => { const s = document.createElement('script'); s.src = BASE + 'tesseract.min.js'; s.onload = y; s.onerror = () => n(new Error('can\'t load the OCR')); document.head.appendChild(s); });
  const src = `const B=${JSON.stringify(BASE)};
const simd=WebAssembly.validate(new Uint8Array([0,97,115,109,1,0,0,0,1,5,1,96,0,1,123,3,2,1,0,10,10,1,8,0,65,0,253,15,253,98,11]));
const core='tesseract-core-'+(simd?'simd-':'')+'lstm';
importScripts(B+core+'.js');
const C=self.TesseractCore;
self.TesseractCore=o=>C(Object.assign({},o,{locateFile:p=>B+(/\\.wasm$/.test(p)?core+'.wasm':p)}));
const F=self.fetch.bind(self);
self.fetch=(u,o)=>F(String(u).replace(/lang\\/(\\w+)\\.traineddata(\\.gz)?$/,'ocr-$1.bin'),o);
importScripts(B+'tesseract-worker.min.js');`;
  try {
    OCR = await Tesseract.createWorker(langs, 1, {
      workerPath: URL.createObjectURL(new Blob([src], { type: 'text/javascript' })), workerBlobURL: false,
      corePath: BASE, langPath: BASE + 'lang', gzip: true, cacheMethod: 'none',
      logger: m => { if (OCRP && m && m.status === 'recognizing text') OCRP(m.progress || 0); }
    });
  } catch (e) { OCR = null; throw new Error('the OCR can\'t start on this device: ' + (e && e.message || e)); }
  OCRL = key;
  return OCR;
}
// Table borders and rules: long straight dark runs, read as | [ ] _ by the OCR. Made white
// first. A run is looked for in a band 3 pixels thick (a scan turned a little moves a line a
// pixel now and then), with gaps of 1 pixel (noise); horizontal: longer than 6% of the width,
// vertical: 4% of the height (more than the strokes of big letters).
function clearLines(cv) {
  const W = cv.width, H = cv.height, g = cv.getContext('2d'), img = g.getImageData(0, 0, W, H), d = img.data;
  const dark = new Uint8Array(W * H);
  for (let i = 0, j = 0; i < dark.length; i++, j += 4) dark[i] = d[j] * 3 + d[j + 1] * 6 + d[j + 2] < 2000 ? 1 : 0;   // luma < ~200
  const wipe = new Uint8Array(W * H);
  // one band (centre line c, n pixels long): at(k, o) = index of pixel k, o = -1/0/+1 across
  const band = (n, at, min) => {
    let s = -1, last = -1;
    for (let k = 0; k <= n; k++) {
      if (k < n && (dark[at(k, -1)] || dark[at(k, 0)] || dark[at(k, 1)])) { if (s < 0) s = k; last = k; continue; }
      if (s >= 0 && (k === n || k - last > 1)) {
        if (last - s + 1 >= min) for (let q = s; q <= last; q++) for (let o = -1; o <= 1; o++) wipe[at(q, o)] = 1;
        s = -1;
      }
    }
  };
  const mh = Math.max(60, W * 0.06 | 0), mv = Math.max(60, H * 0.04 | 0);
  for (let y = 1; y < H - 1; y++) band(W, (x, o) => (y + o) * W + x, mh);
  for (let x = 1; x < W - 1; x++) band(H, (y, o) => y * W + x + o, mv);
  let n = 0;
  for (let i = 0; i < wipe.length; i++) if (wipe[i]) {
    for (const k of [i, i - 1, i + 1, i - W, i + W]) if (k >= 0 && k < wipe.length) { const j = k * 4; d[j] = d[j + 1] = d[j + 2] = 255; }   // and its soft edge
    n++;
  }
  if (n) g.putImageData(img, 0, 0);
  return n;
}
// how well a reading went: letters in words the OCR is sure of (60%+), and the average certainty
function ocrQuality(r) {
  let good = 0, all = 0, conf = 0;
  for (const b of (r.data && r.data.blocks) || []) for (const p of b.paragraphs || []) for (const l of p.lines || []) for (const w of l.words || []) {
    const n = ((w.text || '').match(/[\p{L}\p{N}]/gu) || []).length;
    all += n; conf += (w.confidence || 0) * n; if (w.confidence >= 60) good += n;
  }
  return { good, all, conf: all ? conf / all : 0 };
}
function turnCanvas(cv, deg) {                 // a copy turned clockwise by 90, 180 or 270 degrees
  const t = document.createElement('canvas'), side = deg % 180 !== 0;
  t.width = side ? cv.height : cv.width; t.height = side ? cv.width : cv.height;
  const g = t.getContext('2d');
  g.translate(t.width / 2, t.height / 2); g.rotate(deg * Math.PI / 180); g.drawImage(cv, -cv.width / 2, -cv.height / 2);
  return t;
}
// A scanned page -> { items: its words as pieces for conv.js ({ x, y: baseline, w, size, t },
// page points), w, h (of the page as read), turned: degrees, poor: read badly }.
// Read as it is first; if few words come out sure, the page may be sideways or upside down:
// try it turned 90, 270 and 180 degrees (on a small part), and read the best way whole.
async function ocrPage(page, prog) {
  const T = await ocrEngine(prog);
  const vp = page.getViewport({ scale: 1 });
  const scale = Math.min(300 / 72, 3600 / Math.max(vp.width, vp.height));   // about 300 dpi
  prog(0.03, 'drawing the scan');
  let cv = await render(page, scale);
  try { clearLines(cv); } catch (e) {}           // out of memory: read it as it is
  const read = async (c, from, part, what) => {
    const png = await new Promise((y, n) => c.toBlob(b => b ? y(b) : n(new Error('out of memory on this device')), 'image/png'));
    OCRP = f => prog(from + part * f, what + ' ' + Math.round(f * 100) + '%');
    try { return await T.recognize(png, {}, { blocks: true, text: false }); } finally { OCRP = null; }
  };
  let r = await read(cv, 0.05, 0.95, 'reading the text (OCR)'), q = ocrQuality(r), turned = 0, w = cv.width, h = cv.height;
  const fine = q => q.good >= 20 && q.conf >= 70;
  if (!fine(q) && q.all >= 5) {                 // almost nothing at all: a blank page or a picture, not turned text
    // the four ways are tried on a square from the middle of the page at half size (some 16 times
    // quicker than the whole page); the best is then read whole
    const side = Math.round(Math.min(cv.width, cv.height) * 0.6), sq = document.createElement('canvas');
    sq.width = sq.height = side >> 1;
    sq.getContext('2d').drawImage(cv, (cv.width - side) >> 1, (cv.height - side) >> 1, side, side, 0, 0, sq.width, sq.height);
    let best = 0, bq = null;
    for (const [k, deg] of [[0, 0], [1, 90], [2, 270], [3, 180]]) {
      const t = deg ? turnCanvas(sq, deg) : sq;
      const q2 = ocrQuality(await read(t, 0.05 + 0.3 * k / 4, 0.3 / 4, 'the text seems turned: trying the ways it can go'));
      if (deg) t.width = t.height = 0;
      if (!bq || q2.good > bq.good * 1.3 + 5) { bq = q2; best = deg; }
    }
    sq.width = sq.height = 0;
    if (best) {
      const t = turnCanvas(cv, best);
      const r2 = await read(t, 0.35, 0.65, `reading it turned ${best}°`), q2 = ocrQuality(r2);
      if (q2.good > q.good) { r = r2; q = q2; turned = best; w = t.width; h = t.height; }
      t.width = t.height = 0;
    }
  }
  cv.width = cv.height = 0; cv = null;
  const items = [];
  for (const b of (r.data && r.data.blocks) || []) for (const p of b.paragraphs || []) for (const l of p.lines || []) {
    const ra = l.rowAttributes || {}, lb = l.bbox, bl = l.baseline;
    // font size: Tesseract's row height (x-height and ascenders) is about the size in points
    const rh = ra.rowHeight || ra.row_height;
    const em = (rh > 0 ? rh : (lb.y1 - lb.y0) * 0.8) / scale;
    const row = [];
    for (const w of l.words || []) {
      const t = (w.text || '').trim();
      if (!t || (w.confidence < 30 && !/[\p{L}\p{N}]/u.test(t))) continue;   // specks read as marks
      // two cells that almost touch (a number right after another) can come as one word: cut
      // it where the gap between two letters is much wider than the others
      const sy = (w.symbols || []).filter(x => x.bbox && x.text), parts = [];
      if (sy.length > 1 && sy.map(x => x.text).join('') === w.text) {
        const gaps = sy.slice(1).map((x, k) => x.bbox.x0 - sy[k].bbox.x1), mid = Math.max(2, [...gaps].sort((p, q) => p - q)[gaps.length >> 1]);
        let from = 0;
        gaps.forEach((g, k) => { if (g >= em * scale * 0.25 && g >= mid * 2.5) { parts.push(sy.slice(from, k + 1)); from = k + 1; } });
        parts.push(sy.slice(from));
      }
      const boxes = parts.length > 1 ? parts.map(p => ({ t: p.map(x => x.text).join(''), x0: p[0].bbox.x0, x1: p[p.length - 1].bbox.x1 })) : [{ t, x0: w.bbox.x0, x1: w.bbox.x1 }];
      for (const q of boxes) {
        const cx = (q.x0 + q.x1) / 2;
        let y = w.bbox.y1;
        if (bl && bl.has_baseline !== false && bl.x1 !== bl.x0) y = bl.y0 + (bl.y1 - bl.y0) * (cx - bl.x0) / (bl.x1 - bl.x0);
        row.push({ x: q.x0 / scale, y: y / scale, w: (q.x1 - q.x0) / scale, size: Math.max(4, em), t: q.t, b: false, i: false });
      }
    }
    // a list's bullet is often read as * « ° ©: alone, small and well apart from the text
    if (row.length > 1 && /^[*«»°©®@•·¢]$/.test(row[0].t) && row[0].w < em * 0.7 && row[1].x - row[0].x - row[0].w > em * 0.5) row[0].t = '•';
    items.push(...row);
  }
  return { items, w: w / scale, h: h / scale, turned, poor: q.all >= 5 && !(q.good >= 20 && q.conf >= 55) };
}

// ---------------------------------------------------------------- 5. to Word or Excel
async function goOffice() {
  const f = $('oPick').files[0]; if (!f) return;
  begin('Converting...');
  let view = null;
  try {
    const bytes = new Uint8Array(await f.arrayBuffer());
    step(0.02, 'opening');
    view = await openView(bytes, true);
    const n = view.numPages, want = $('oRange').value.trim();
    const pages = want ? [...parseRanges(want, n)].sort((a, b) => a - b) : Array.from({ length: n }, (_, i) => i + 1);
    if (!pages.length) throw new Error('no such pages: the PDF has ' + plural(n, 'page'));
    const C = await import(BASE + 'conv.js'), m = await pdfjs(), x = S.ofmt === 'xlsx';
    const r = await (x ? C.toXlsx : C.toDocx)(m, view, pages, { breaks: S.obreaks, perPage: S.osheets, ocr: S.oocr ? ocrPage : null }, step, checkStop);
    if (!r.chars) throw new Error('no text in ' + (pages.length > 1 ? 'these pages' : 'this page') + (S.oocr ? ': the OCR found none either' : ': it is a scan (pictures). Turn on "Read the scanned pages"'));
    step(0.97, 'saving');
    const name = baseName(f.name) + (x ? '.xlsx' : '.docx');
    const w = await saveFile(name, r.blob);
    line(name, 'g', plural(pages.length, 'page') + ', ' + kb(r.blob.size)); line('', 'k', 'saved ' + w);
    if (r.read.length) line('', 'k', 'read with the OCR: ' + (r.read.length > 1 ? 'pages ' : 'page ') + r.read.join(', ') + '. Check the text: the OCR can mistake some letters, and bold or italic are not seen');
    const pl = a => (a.length > 1 ? 'pages ' : 'page ') + a.join(', ');
    for (const [deg, a] of Object.entries(r.turned || {})) line('', 'k', pl(a) + `: the text was turned, read it turned ${deg}°`);
    if (r.poor && r.poor.length) line('', 'e', pl(r.poor) + ': read badly. The text must be straight (not sideways or upside down) and in focus: scan or photograph the page again, straight and sharp, and try again');
    if (r.scans.length) line('', 'e', 'no text on ' + (r.scans.length > 1 ? 'pages ' : 'page ') + r.scans.join(', ') + (S.oocr ? ': left empty' : ' (scans): left empty'));
    told('office', r.blob.size, 0);
    end(x ? 'Excel file made' : 'Word file made');
  } catch (e) { line(f.name, 'e', e.message || String(e)); end('Not done'); }
  finally { closeView(view); }
}

// ---------------------------------------------------------------- 6. scan
// Each photo is a page: { f: the photo, quad: the corners (0 to 1), none: no page found (the whole
// photo is kept), rot, jpg, w, h, url, st, err }.
// The pages are made one at a time (scan.js, in the encoder's Worker); only the photo's file and
// the finished JPEG are kept, not the pixels. The board's screen follows: /stage.
const FULL = [[0, 0], [1, 0], [1, 1], [0, 1]];
let cQ = Promise.resolve(), stQ = Promise.resolve();
function stage(k, n) { stQ = stQ.then(() => qa.post('/stage', '', { k, n: n == null ? cPages.filter(p => p.jpg).length : n })).catch(() => {}); }
async function photo(f, max) {                  // -> a canvas, turned as the camera was held
  let b;
  try { b = await createImageBitmap(f, { imageOrientation: 'from-image' }); }
  catch (e) { throw new Error('can\'t open this picture'); }
  const s = Math.min(1, max / Math.max(b.width, b.height)), cv = document.createElement('canvas');
  cv.width = Math.max(1, Math.round(b.width * s)); cv.height = Math.max(1, Math.round(b.height * s));
  const g = cv.getContext('2d', { willReadFrequently: true }); g.imageSmoothingQuality = 'high'; g.fillStyle = '#fff'; g.fillRect(0, 0, cv.width, cv.height); g.drawImage(b, 0, 0, cv.width, cv.height);
  b.close && b.close();
  return cv;
}
const pixels = cv => cv.getContext('2d').getImageData(0, 0, cv.width, cv.height).data;
async function findIn(cv) {
  const s = Math.min(1, 400 / Math.max(cv.width, cv.height)), t = document.createElement('canvas');
  t.width = Math.round(cv.width * s); t.height = Math.round(cv.height * s);
  const g = t.getContext('2d', { willReadFrequently: true }); g.imageSmoothingQuality = 'high'; g.drawImage(cv, 0, 0, t.width, t.height);
  const px = pixels(t); return encoder().run('findPaper', { px: px.buffer, w: t.width, h: t.height }, [px.buffer]);
}
function cMake(p) {                             // in line: the page's picture, made (again)
  p.v = (p.v || 0) + 1; const v = p.v; cBusy++; p.st = 'waiting'; p.err = ''; cDraw();
  const gone = () => p.v !== v || !cPages.includes(p);
  const say = (k, t) => { p.st = t; stage(k, cPages.indexOf(p) + 1); cDraw(); };
  cQ = cQ.then(async () => {
    if (gone()) return;
    try {
      say('find', 'looking for the page...');
      const cv = await photo(p.f, 3400);
      if (!p.quad) { const r = await findIn(cv); p.quad = r.sure ? r.quad : FULL; p.none = !r.sure; }
      if (gone()) return;
      say('crop', 'cropping...');
      const px = pixels(cv), w = cv.width, h = cv.height; cv.width = cv.height = 0;
      const c = await encoder().run('cropPaper', { px: px.buffer, w, h, quad: p.quad, rot: p.rot, max: 2200 }, [px.buffer]);
      if (gone()) return;
      say('filter', 'applying the filter...');
      const r = await encoder().run('cleanPaper', { px: c.out.buffer, w: c.w, h: c.h, look: S.slook, q: 76 }, [c.out.buffer]);
      if (gone()) return;
      if (p.url) URL.revokeObjectURL(p.url);
      p.jpg = r.out; p.w = r.w; p.h = r.h; p.url = URL.createObjectURL(new Blob([r.out], { type: 'image/jpeg' })); p.st = '';
    } catch (e) { if (!gone()) { p.st = ''; p.err = e.message || String(e); } }
  }).then(() => { cBusy--; cDraw(); if (!cBusy && S.tab === 'scan') stage('page'); });
}
function cAdd(files) {
  for (const f of files) { const p = { f, rot: 0 }; cPages.push(p); cMake(p); }
  if (!$('cName').value) { const d = new Date(), z = n => String(n).padStart(2, '0'); $('cName').value = `Scan ${d.getFullYear()}-${z(d.getMonth() + 1)}-${z(d.getDate())} ${z(d.getHours())}.${z(d.getMinutes())}`; }
}
function cDraw() {
  const box = $('cList');
  while (box.children.length > cPages.length) box.lastChild.remove();
  cPages.forEach((p, i) => {
    let d = box.children[i];
    if (!d) {
      d = document.createElement('div'); d.className = 'shot';
      d.innerHTML = '<div class="pic"></div><small></small><div class="row"><button class="mini" title="Before">◀</button><button class="mini" title="Turn">↻</button><button class="mini" title="After">▶</button><button class="mini" title="Remove">✕</button></div>';
      box.appendChild(d);
    }
    const pic = d.firstChild, want = p.st ? '' : p.url || '';
    if (pic.dataset.u !== want || !want) { pic.dataset.u = want; pic.textContent = ''; if (want) { const m = new Image(); m.src = want; m.alt = 'Page ' + (i + 1); pic.appendChild(m); } else pic.textContent = p.err ? '⚠️' : '⏳'; }
    const t = d.children[1]; t.textContent = p.err || p.st || (p.none ? 'page not found: tap to crop' : 'Page ' + (i + 1)); t.className = p.err || (!p.st && p.none) ? 'w' : '';
    const b = d.querySelectorAll('button'), mv = k => { if (busy) return; [cPages[i], cPages[k]] = [cPages[k], cPages[i]]; cDraw(); };
    b[0].disabled = !i; b[2].disabled = i === cPages.length - 1;
    b[0].onclick = () => mv(i - 1); b[2].onclick = () => mv(i + 1);
    b[1].onclick = () => { if (busy) return; p.rot = (p.rot + 1) & 3; cMake(p); };
    b[3].onclick = () => { if (busy) return; cPages.splice(i, 1); if (p.url) URL.revokeObjectURL(p.url); if (!cPages.length) $('cName').value = ''; cDraw(); if (!cBusy) stage(cPages.length ? 'page' : 'photo'); };
    pic.onclick = () => { if (!busy && !p.st) eOpen(p); };
  });
  $('cOpt').classList.toggle('hide', !cPages.length);
  $('cShoot').textContent = cPages.length ? '📷 Next page' : '📷 Take a photo';
  counts();
}
// the corners by hand
let E = null;
async function eOpen(p) {
  let cv; try { cv = await photo(p.f, 1400); } catch (e) { return; }
  E = { p, quad: (p.quad || FULL).map(q => [...q]), rot: p.rot, cv, none: p.none };
  $('edit').classList.remove('hide'); $('p_scan').classList.add('hide');
  // in the page, not over it: the app's frame is as tall as its page, not as the window
  const W = Math.max(180, $('edit').clientWidth - 72), H = Math.max(260, screen.height - 330), s = Math.min(W / cv.width, H / cv.height, 1.5);
  $('eBox').style.width = Math.round(cv.width * s) + 'px'; $('eBox').style.height = Math.round(cv.height * s) + 'px';
  const c = $('ePic'); c.width = cv.width; c.height = cv.height; c.getContext('2d').drawImage(cv, 0, 0);
  const svg = $('eSvg'); svg.querySelectorAll('circle').forEach(x => x.remove());
  for (let k = 0; k < 4; k++) {
    const o = document.createElementNS('http://www.w3.org/2000/svg', 'circle'); o.setAttribute('r', 16); svg.appendChild(o);
    o.onpointerdown = ev => { ev.preventDefault(); o.setPointerCapture(ev.pointerId); const b = $('eBox').getBoundingClientRect(); E.drag = { k, dx: ev.clientX - b.left - E.quad[k][0] * b.width, dy: ev.clientY - b.top - E.quad[k][1] * b.height }; eShow(); };
    o.onpointermove = ev => { if (!E || !E.drag || E.drag.k !== k) return; const b = $('eBox').getBoundingClientRect(), lim = v => Math.min(1, Math.max(0, v)); E.quad[k] = [lim((ev.clientX - b.left - E.drag.dx) / b.width), lim((ev.clientY - b.top - E.drag.dy) / b.height)]; E.none = false; eShow(); };
    o.onpointerup = o.onpointercancel = () => { if (E) { E.drag = null; eShow(); } };
  }
  eShow(); $('edit').scrollIntoView({ block: 'start' });
}
const eGood = q => q.every((c, k) => { const n = q[(k + 1) % 4], m = q[(k + 2) % 4]; return (n[0] - c[0]) * (m[1] - n[1]) - (n[1] - c[1]) * (m[0] - n[0]) > 0.002; });
function eShow() {
  const b = $('eBox'), w = parseFloat(b.style.width), h = parseFloat(b.style.height), q = E.quad;
  $('ePoly').setAttribute('points', q.map(p => p[0] * w + ',' + p[1] * h).join(' '));
  $('eSvg').querySelectorAll('circle').forEach((o, k) => { o.setAttribute('cx', q[k][0] * w); o.setAttribute('cy', q[k][1] * h); });
  $('eOk').disabled = !eGood(q); $('eTurn').textContent = '↻ Turn' + (E.rot ? ' (' + E.rot * 90 + '°)' : '');
  const l = $('eLoupe'); l.classList.toggle('hide', !E.drag);
  if (E.drag) {                                 // what is under the finger, larger, in the corner away from it
    const p = q[E.drag.k], g = l.getContext('2d'), r = 110 / 2 / 2.5 * E.cv.width / w;
    l.style.left = p[0] < 0.5 ? (w - 110) + 'px' : '0'; l.style.top = p[1] < 0.5 ? (h - 110) + 'px' : '0';
    g.fillStyle = '#000'; g.fillRect(0, 0, 110, 110); g.drawImage(E.cv, p[0] * E.cv.width - r, p[1] * E.cv.height - r, 2 * r, 2 * r, 0, 0, 110, 110);
    g.strokeStyle = '#ef4444'; g.lineWidth = 1.5; g.beginPath(); g.moveTo(55, 35); g.lineTo(55, 75); g.moveTo(35, 55); g.lineTo(75, 55); g.stroke();
  }
}
function eClose() { $('edit').classList.add('hide'); $('p_scan').classList.toggle('hide', S.tab !== 'scan'); if (E) E.cv.width = E.cv.height = 0; E = null; }
$('eNo').onclick = eClose;
$('eAll').onclick = () => { E.quad = FULL.map(q => [...q]); E.none = false; eShow(); };
$('eTurn').onclick = () => { E.rot = (E.rot + 1) & 3; eShow(); };
$('eAuto').onclick = async () => { const e = E; $('eAuto').disabled = true; try { const r = await findIn(e.cv); if (E !== e) return; if (r.quad) { e.quad = r.quad.map(q => [...q]); e.none = false; eShow(); } else qa.toast('No page found: drag the corners', true); } catch (x) {} finally { $('eAuto').disabled = false; } };
$('eOk').onclick = () => { const { p, quad, rot, none } = E; Object.assign(p, { quad, rot, none }); eClose(); cMake(p); };
$('cShoot').onclick = () => { if (busy) return; if (!cBusy) stage('photo'); $('cCam').click(); };
$('cAttach').onclick = () => { if (!busy) $('cPick').click(); };
$('cCam').onchange = $('cPick').onchange = e => { const f = [...e.target.files]; e.target.value = ''; cAdd(f); };
$('cNew').onclick = () => { if (busy) return; cPages.forEach(p => p.url && URL.revokeObjectURL(p.url)); cPages.length = 0; $('cName').value = ''; $('run').classList.add('hide'); cDraw(); stage('photo'); };
async function goScan() {
  const L = cPages.filter(p => p.jpg); if (!L.length || cBusy) return;
  begin('Making the PDF...'); stage('save', L.length);
  try {
    const doc = await PDFDocument.create();
    for (let i = 0; i < L.length; i++) {
      checkStop(); step(i / L.length * 0.9, `page ${i + 1} of ${L.length}`);
      const p = L[i], img = await doc.embedJpg(p.jpg);
      let [W, H] = PAGES[S.ssize] || PAGES.a4;
      if (S.ssize === 'pic') { const s = 842 / Math.max(p.w, p.h); W = p.w * s; H = p.h * s; } else if (p.w > p.h) [W, H] = [H, W];
      const s = Math.min(W / p.w, H / p.h), w = p.w * s, h = p.h * s;
      doc.addPage([W, H]).drawImage(img, { x: (W - w) / 2, y: (H - h) / 2, width: w, height: h });
    }
    step(0.95, 'saving');
    const bytes = await doc.save({ useObjectStreams: true }), name = ($('cName').value.replace(/[\\/:*?"<>|\u0000-\u001f]/g, '').replace(/\.pdf$/i, '').replace(/^\.+/, '').trim() || 'Scan') + '.pdf';
    const w = await saveFile(name, bytes);
    line(name, 'g', plural(L.length, 'page') + ', ' + kb(bytes.length)); line('', 'k', 'saved ' + w);
    await stQ; told('scan', bytes.length, 0, L.length);
    end('Scan saved');
  } catch (e) { line('', 'e', e.message || String(e)); stage('page'); end('Not done'); }
}

// ---------------------------------------------------------------- the page
function counts() {
  const z = $('zFiles').files.length;
  $('zGo').disabled = busy || !z; $('zGo').textContent = z ? '🗜️ Compress ' + plural(z, 'PDF') : 'Choose some PDFs';
  $('mGo').disabled = busy || mItems.length < 2;
  if (pView) pShow();
  const t = S.what === 'pics' ? tItems.length : $('tText').value.trim().length;
  const o = $('oPick').files.length, c = cPages.filter(p => p.jpg).length;
  $('cGo').disabled = busy || !!cBusy || !c; $('cGo').textContent = cBusy ? 'Getting the pages ready...' : c ? '📄 Make the PDF: ' + plural(c, 'page') : 'Take a photo first';
  $('oGo').disabled = busy || !o; $('oGo').textContent = o ? (S.ofmt === 'xlsx' ? '📊 Make the Excel file' : '📝 Make the Word file') : 'Choose a PDF';
  $('tGo').disabled = busy || !t; $('tGo').textContent = !t ? (S.what === 'pics' ? 'Choose some pictures' : 'Write or paste a text') : '📄 Make the PDF';
}
const SEL = ['slook', 'ssize', 'lvl', 'keep', 'size', 'margin', 'pics', 'font'];
function show() {
  document.querySelectorAll('#tabs button').forEach(b => b.classList.toggle('on', b.dataset.v === S.tab));
  document.querySelectorAll('#ofmt button').forEach(b => b.classList.toggle('on', b.dataset.v === S.ofmt));
  $('oBreaksF').classList.toggle('hide', S.ofmt !== 'docx'); $('oSheetsF').classList.toggle('hide', S.ofmt !== 'xlsx');
  $('obreaks').checked = !!S.obreaks; $('osheets').checked = !!S.osheets; $('oocr').checked = !!S.oocr; $('olang').value = LANGS[S.olang] ? S.olang : 'ita+eng'; $('olangF').classList.toggle('hide', !S.oocr);
  for (const t of ['scan', 'zip', 'merge', 'pages', 'topdf', 'office']) $('p_' + t).classList.toggle('hide', S.tab !== t);
  document.querySelectorAll('#what button').forEach(b => b.classList.toggle('on', b.dataset.v === S.what));
  $('tPics').classList.toggle('hide', S.what !== 'pics'); $('tTxt').classList.toggle('hide', S.what === 'pics');
  $('picsF').classList.toggle('hide', S.what !== 'pics'); $('fontF').classList.toggle('hide', S.what === 'pics');
  for (const k of SEL) $(k).value = S[k];
  $('scan').checked = !!S.scan; $('toB').checked = !!S.toB; $('folder').value = S.folder;
  $('folderF').classList.toggle('hide', !S.toB); $('scanW').classList.toggle('hide', !S.scan);
  $('whereTo').textContent = S.toB ? 'on the QuasiPC, in ' + S.folder : 'in Downloads on this device';
  counts();
}
let saveT;
function changed() { show(); clearTimeout(saveT); saveT = setTimeout(() => qa.post('/set', S).catch(() => {}), 600); }
for (const k of SEL) $(k).onchange = () => { S[k] = $(k).value; changed(); };
$('slook').onchange = () => { S.slook = $('slook').value; changed(); cPages.forEach(cMake); };
$('scan').onchange = () => { S.scan = $('scan').checked; changed(); };
$('toB').onchange = () => { S.toB = $('toB').checked; changed(); };
$('folder').onchange = () => { S.folder = '/' + ($('folder').value.trim().replace(/^\/+|\/+$/g, '') || 'PDF Tools'); changed(); };
document.querySelectorAll('#tabs button').forEach(b => b.onclick = () => { if (!busy) { if (b.dataset.v !== S.tab && (b.dataset.v === 'scan' || S.tab === 'scan')) stage(b.dataset.v !== 'scan' ? 'idle' : cPages.length ? 'page' : 'photo'); S.tab = b.dataset.v; eClose(); $('run').classList.add('hide'); changed(); } });
document.querySelectorAll('#what button').forEach(b => b.onclick = () => { S.what = b.dataset.v; changed(); });
$('zFiles').onchange = () => counts();
$('oPick').onchange = () => counts();
document.querySelectorAll('#ofmt button').forEach(b => b.onclick = () => { S.ofmt = b.dataset.v; changed(); });
$('obreaks').onchange = () => { S.obreaks = $('obreaks').checked; changed(); };
$('osheets').onchange = () => { S.osheets = $('osheets').checked; changed(); };
$('oocr').onchange = () => { S.oocr = $('oocr').checked; changed(); };
$('olang').onchange = () => { S.olang = $('olang').value; changed(); };
$('cGo').onclick = goScan; $('zGo').onclick = goCompress; $('mGo').onclick = goMerge; $('pGo').onclick = goPages; $('tGo').onclick = goToPdf; $('oGo').onclick = goOffice;
(async () => {
  try { const g = await qa.get('/get'); if (g.cfg && typeof g.cfg == 'object') Object.assign(S, g.cfg); totals(g.stats); } catch (e) {}
  if (!LV[S.lvl]) S.lvl = 'mid';
  show();
  if (S.tab === 'scan') stage('photo');
})();
