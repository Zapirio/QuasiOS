// AI Corrector, the cleaning: the characters AI tools leave in a text (the rules of the
// AI Corrector add-in for Word), and the files that hold text (plain text, CSV, JSON, HTML,
// Word .docx, OpenDocument .odt). It all runs on the phone or PC that opened the page.
// Copyright 2026 Zapirio. Licensed under the Apache License, Version 2.0.
'use strict';
const AC = (() => {

// ---------------------------------------------------------------- the rules
// Removed: invisible and formatting characters.
const INVIS = new Set([0x200B, 0x200C, 0x200D, 0x200E, 0x200F, 0x202A, 0x202B, 0x202C, 0x202D, 0x202E,
  0x2060, 0x2061, 0x2062, 0x2063, 0x2064, 0x2066, 0x2067, 0x2068, 0x2069, 0x61C, 0x34F, 0x180E, 0xAD, 0xFEFF,
  0x115F, 0x1160, 0x3164, 0xFFA0]);
// Replaced: [character, replacement, kind]
const MAP = new Map();
const add = (kind, rep, ...cps) => { for (const c of cps) MAP.set(c, [rep, kind]); };
add('space', ' ', 0xA0, 0x1680, 0x2000, 0x2001, 0x2002, 0x2003, 0x2004, 0x2005, 0x2006, 0x2007, 0x2008, 0x2009, 0x200A, 0x202F, 0x205F, 0x3000);
add('quote', "'", 0x2018, 0x2019, 0x201A, 0x201B);
add('quote', '"', 0x201C, 0x201D, 0x201E, 0x201F);
add('dash', '-', 0x2010, 0x2011, 0x2012, 0x2013, 0x2014, 0x2015, 0x2212);
add('dots', '...', 0x2026);
add('slash', '/', 0x2044, 0x2215);
// look-alike letters (Cyrillic, Greek, IPA): [code, Latin letter]
const LOOK = [[0x430, 'a'], [0x435, 'e'], [0x43E, 'o'], [0x440, 'p'], [0x441, 'c'], [0x443, 'y'], [0x445, 'x'], [0x456, 'i'],
  [0x4CF, 'l'], [0x501, 'd'], [0x455, 's'], [0x458, 'j'], [0x4BB, 'h'], [0x51B, 'q'], [0x51D, 'w'], [0x44C, 'b'], [0xA645, 's'],
  [0x410, 'A'], [0x412, 'B'], [0x415, 'E'], [0x41A, 'K'], [0x41C, 'M'], [0x41D, 'H'], [0x41E, 'O'], [0x420, 'P'], [0x421, 'C'],
  [0x422, 'T'], [0x425, 'X'], [0x408, 'J'], [0x405, 'S'], [0x406, 'I'], [0x42C, 'b'], [0x4C0, 'I'],
  [0x3BF, 'o'], [0x3B1, 'a'], [0x3BD, 'v'], [0x3C1, 'p'], [0x3F2, 'c'], [0x3F5, 'e'],
  [0x391, 'A'], [0x392, 'B'], [0x395, 'E'], [0x396, 'Z'], [0x397, 'H'], [0x399, 'I'], [0x39A, 'K'], [0x39C, 'M'], [0x39D, 'N'],
  [0x39F, 'O'], [0x3A1, 'P'], [0x3A4, 'T'], [0x3A5, 'Y'], [0x3A7, 'X'], [0x3F9, 'C'], [0x3DC, 'F'],
  [0x251, 'a'], [0x261, 'g'], [0x26A, 'I'], [0x26B, 'l'], [0x274, 'N'], [0x281, 'R'], [0x283, 'S'], [0x28B, 'v'], [0x3C7, 'x']];
for (const [c, l] of LOOK) add('look', l, c);
for (let c = 0xFF01; c <= 0xFF5E; c++) add('wide', String.fromCharCode(c - 0xFEE0), c);   // fullwidth ASCII

const KINDS = {
  inv: 'invisible characters (zero-width spaces, direction marks, soft hyphens...)',
  hid: 'hidden marks (Unicode tags, variation selectors)',
  space: 'unusual spaces (non-breaking, thin, wide...)',
  line: 'line and paragraph separators',
  quote: 'typographic quotes and apostrophes',
  dash: 'long dashes and minus signs',
  dots: 'ellipses (…)',
  slash: 'fraction and division slashes',
  look: 'look-alike letters (Cyrillic, Greek)',
  wide: 'fullwidth letters and signs',
  md: 'Markdown marks (**, #, `)'
};
const OPT = { quote: 'quotes', dash: 'dashes', dots: 'dots', slash: 'dots', space: 'spaces' };

// what the cleaning would change (for the entities of HTML / XML: only those get decoded)
const target = c => INVIS.has(c) || MAP.has(c) || c === 0x2028 || c === 0x2029 || (c >= 0xFE00 && c <= 0xFE0F) ||
  (c >= 0xE0000 && c <= 0xE007F) || (c >= 0xE0100 && c <= 0xE01EF);

const PICT = /\p{Extended_Pictographic}|[\u{1F3FB}-\u{1F3FF}\uFE0F]/u,   // emoji, skin tones, the emoji selector
      LETTER = /[\p{L}\p{M}]/u, LATIN = /[A-Za-z]/, WLATIN = /[A-Za-z\uFF21-\uFF3A\uFF41-\uFF5A]/;   // fullwidth Latin counts as Latin
const isLook = c => { const m = MAP.get(c); return m && m[1] === 'look'; };

// Mostly Latin letters? (then a word made only of look-alike letters is a disguised one)
function latinShare(s) {
  let a = 0, o = 0;
  for (const ch of s) { if (WLATIN.test(ch)) a++; else if (LETTER.test(ch)) o++; if (a + o > 200000) break; }
  return a + o ? a / (a + o) : 1;
}

// ---------------------------------------------------------------- one text
// o: { quotes, dashes, dots, spaces, look: 'smart' | 'all' | 'off', emoji, md }
// ctx: { st: {kind: count}, latin: 0..1, nl: the line separator's replacement,
//        esc: rep -> the text to write (or null: keep the character as it is), marks: [] or null }
function clean(s, o, ctx) {
  const st = ctx.st, out = [], esc = ctx.esc || (r => r), marks = ctx.marks;
  let i = 0, flag = false;                       // inside a flag's tag sequence (🏴 + tags): kept
  const n = s.length;
  const word = at => (s.slice(Math.max(0, at - 64), at).match(/[\p{L}\p{M}]*$/u)[0] + s.slice(at, at + 64).match(/^[\p{L}\p{M}]*/u)[0]);
  const prev = at => at <= 0 ? '' : (at >= 2 && s.charCodeAt(at - 1) >= 0xDC00 && s.charCodeAt(at - 1) < 0xE000 ? s.slice(at - 2, at) : s[at - 1]);
  const drop = (kind, at, len) => { st[kind] = (st[kind] || 0) + 1; if (marks) marks.push([at, len, kind, '']); };
  while (i < n) {
    const c = s.codePointAt(i), len = c > 0xFFFF ? 2 : 1, ch = s.slice(i, i + len);
    if (c === 0x1F3F4) flag = true;
    else if (flag && !(c >= 0xE0020 && c <= 0xE007F)) flag = false;
    // hidden: tags (not in a flag), variation selectors (not on an emoji)
    if ((c >= 0xE0000 && c <= 0xE007F && !(flag && o.emoji)) || (c >= 0xE0100 && c <= 0xE01EF) ||
        (c >= 0xFE00 && c <= 0xFE0F && !(o.emoji && (c === 0xFE0E || c === 0xFE0F) && (PICT.test(prev(i)) || s.charCodeAt(i + 1) === 0x20E3)))) {
      if (c === 0xE007F) flag = false;
      drop('hid', i, len); i += len; continue;
    }
    if (INVIS.has(c)) {
      // the joiner inside an emoji (👨‍👩‍👧) stays
      if (c === 0x200D && o.emoji && i + 1 < n && PICT.test(prev(i)) && PICT.test(String.fromCodePoint(s.codePointAt(i + 1)))) { out.push(ch); i += len; continue; }
      drop('inv', i, len); i += len; continue;
    }
    if (c === 0x2028 || c === 0x2029) {
      const r = esc(ctx.nl != null ? (c === 0x2029 && ctx.nl === '\n' ? '\n\n' : ctx.nl) : ' ');
      if (r == null) { out.push(ch); } else { out.push(r); st.line = (st.line || 0) + 1; if (marks) marks.push([i, len, 'line', r]); }
      i += len; continue;
    }
    const m = MAP.get(c);
    if (m) {
      const [rep, kind] = m;
      let go = true;
      if (OPT[kind] && o[OPT[kind]] === false) go = false;
      if (kind === 'look' || kind === 'wide') {
        if (o.look === 'off') go = false;
        else if (o.look !== 'all') {
          if (kind === 'wide') go = ctx.latin > 0.6;
          else { const w = word(i); go = LATIN.test(w) || (ctx.latin > 0.6 && [...w].every(x => isLook(x.codePointAt(0)) || LATIN.test(x) || /\p{M}/u.test(x))); }
        }
      }
      const r = go ? esc(rep) : null;
      if (r == null) out.push(ch);
      else { out.push(r); st[kind] = (st[kind] || 0) + 1; if (marks) marks.push([i, len, kind, rep]); }
      i += len; continue;
    }
    out.push(ch); i += len;
  }
  return out.join('');
}

// Markdown marks left by a chat (plain text only): **bold**, __bold__, *italic*, `code`, # titles, ---
function unMarkdown(s, st) {
  let k = 0;
  const r = (re, f) => { s = s.replace(re, (...a) => { k++; return f(...a); }); };
  r(/^(#{1,6})[ \t]+/gm, () => '');
  r(/\*\*(?=\S)([^*\n]+?)\*\*/g, (m, a) => a);
  r(/__(?=\S)([^_\n]+?)__/g, (m, a) => a);
  r(/(^|[^*\w])\*(?=[^\s*])([^*\n]+?)\*(?![\w*])/gm, (m, a, b) => a + b);
  r(/`([^`\n]+)`/g, (m, a) => a);
  r(/^[ \t]*([-*_])(?:[ \t]*\1){2,}[ \t]*$/gm, () => '');
  if (k) st.md = (st.md || 0) + k;
  return s;
}

// ---------------------------------------------------------------- the kinds of files
const escXml = r => r.replace(/[&<>]/g, c => c === '&' ? '&amp;' : c === '<' ? '&lt;' : '&gt;');
// a text node of HTML / XML: the entities of characters to clean are decoded first
function cleanNode(t, o, ctx, html) {
  t = t.replace(/&#(x[0-9a-f]+|\d+);/gi, (m, v) => { const c = v[0] === 'x' || v[0] === 'X' ? parseInt(v.slice(1), 16) : +v; return c > 0 && c < 0x110000 && target(c) ? String.fromCodePoint(c) : m; });
  if (html) t = t.replace(/&nbsp;/g, ' ');
  return clean(t, o, ctx);
}
function cleanMarkup(s, o, ctx, html) {
  ctx.esc = escXml; ctx.nl = ' ';
  // script, style, comments and CDATA stay as they are
  return s.split(/(<script[\s\S]*?<\/script>|<style[\s\S]*?<\/style>|<!--[\s\S]*?-->|<!\[CDATA\[[\s\S]*?\]\]>)/i)
    .map((part, k) => k % 2 ? part : part.replace(/>([^<]+)</g, (m, t) => '>' + cleanNode(t, o, ctx, html) + '<')).join('');
}
function cleanCsv(s, o, ctx, sep) {
  ctx.nl = ' ';
  return s.split(/("(?:[^"]|"")*")/).map((part, k) => {
    if (k % 2) { ctx.esc = r => r.replace(/"/g, '""'); return '"' + clean(part.slice(1, -1), o, ctx) + '"'; }
    ctx.esc = r => /["\n]/.test(r) || r.includes(sep) ? null : r;     // outside quotes: nothing that would split a field
    return clean(part, o, ctx);
  }).join('');
}
function cleanJson(s, o, ctx) {
  ctx.esc = r => r.replace(/\\/g, '\\\\').replace(/"/g, '\\"'); ctx.nl = ' ';
  return clean(s, o, ctx);
}

// text files: the bytes -> text (UTF-8, UTF-16 with BOM, or Windows-1252), and back to UTF-8
function decode(b) {
  if (b[0] === 0xEF && b[1] === 0xBB && b[2] === 0xBF) return { t: new TextDecoder('utf-8').decode(b.subarray(3)), bom: true };
  if (b[0] === 0xFF && b[1] === 0xFE) return { t: new TextDecoder('utf-16le').decode(b.subarray(2)), bom: true };
  if (b[0] === 0xFE && b[1] === 0xFF) return { t: new TextDecoder('utf-16be').decode(b.subarray(2)), bom: true };
  try { return { t: new TextDecoder('utf-8', { fatal: true }).decode(b), bom: false }; }
  catch (e) { return { t: new TextDecoder('windows-1252').decode(b), bom: false, ansi: true }; }
}
const encode = (t, bom) => { const u = new TextEncoder().encode(t); if (!bom) return u; const r = new Uint8Array(u.length + 3); r.set([0xEF, 0xBB, 0xBF]); r.set(u, 3); return r; };

// ---------------------------------------------------------------- ZIP (.docx, .odt)
const u16 = (d, p) => d.getUint16(p, true), u32 = (d, p) => d.getUint32(p, true);
async function pipe(u8, stream) { return new Uint8Array(await new Response(new Blob([u8]).stream().pipeThrough(stream)).arrayBuffer()); }
let CRC;
function crc32(u8) {
  if (!CRC) { CRC = new Uint32Array(256); for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320 ^ (c >>> 1) : c >>> 1; CRC[n] = c >>> 0; } }
  let c = 0xFFFFFFFF; for (let i = 0; i < u8.length; i++) c = CRC[(c ^ u8[i]) & 255] ^ (c >>> 8); return (c ^ 0xFFFFFFFF) >>> 0;
}
function readZip(b) {
  const d = new DataView(b.buffer, b.byteOffset, b.byteLength);
  let e = -1;
  for (let p = b.length - 22; p >= Math.max(0, b.length - 65557); p--) if (u32(d, p) === 0x06054b50) { e = p; break; }
  if (e < 0) throw new Error('not a valid file (no ZIP directory)');
  const n = u16(d, e + 10), cd = u32(d, e + 16);
  if (n === 0xFFFF || cd === 0xFFFFFFFF) throw new Error('this file is too big (ZIP64)');
  const list = [];
  for (let p = cd, k = 0; k < n; k++) {
    if (u32(d, p) !== 0x02014b50) throw new Error('damaged file (ZIP directory)');
    const flags = u16(d, p + 8), method = u16(d, p + 10), time = u16(d, p + 12), date = u16(d, p + 14), crc = u32(d, p + 16),
      csize = u32(d, p + 20), usize = u32(d, p + 24), fl = u16(d, p + 28), xl = u16(d, p + 30), cl = u16(d, p + 32), lho = u32(d, p + 42);
    const nameB = b.slice(p + 46, p + 46 + fl), name = new TextDecoder().decode(nameB);
    p += 46 + fl + xl + cl;
    if (u32(d, lho) !== 0x04034b50) throw new Error('damaged file (ZIP entry)');
    const at = lho + 30 + u16(d, lho + 26) + u16(d, lho + 28);
    list.push({ name, nameB, flags: flags & ~8, method, time, date, crc, csize, usize, data: b.subarray(at, at + csize) });
  }
  return list;
}
async function unzipOne(f) {
  if (f.method === 0) return f.data;
  if (f.method !== 8) throw new Error('unknown compression in ' + f.name);
  return pipe(f.data, new DecompressionStream('deflate-raw'));
}
function writeZip(list) {
  const parts = [], cd = [];
  let off = 0;
  for (const f of list) {
    const h = new DataView(new ArrayBuffer(30));
    h.setUint32(0, 0x04034b50, true); h.setUint16(4, 20, true); h.setUint16(6, f.flags, true); h.setUint16(8, f.method, true);
    h.setUint16(10, f.time, true); h.setUint16(12, f.date, true); h.setUint32(14, f.crc, true); h.setUint32(18, f.data.length, true);
    h.setUint32(22, f.usize, true); h.setUint16(26, f.nameB.length, true); h.setUint16(28, 0, true);
    const c = new DataView(new ArrayBuffer(46));
    c.setUint32(0, 0x02014b50, true); c.setUint16(4, 20, true); c.setUint16(6, 20, true); c.setUint16(8, f.flags, true); c.setUint16(10, f.method, true);
    c.setUint16(12, f.time, true); c.setUint16(14, f.date, true); c.setUint32(16, f.crc, true); c.setUint32(20, f.data.length, true);
    c.setUint32(24, f.usize, true); c.setUint16(28, f.nameB.length, true); c.setUint32(42, off, true);
    parts.push(new Uint8Array(h.buffer), f.nameB, f.data);
    cd.push(new Uint8Array(c.buffer), f.nameB);
    off += 30 + f.nameB.length + f.data.length;
  }
  const cdLen = cd.reduce((a, x) => a + x.length, 0), e = new DataView(new ArrayBuffer(22));
  e.setUint32(0, 0x06054b50, true); e.setUint16(8, list.length, true); e.setUint16(10, list.length, true);
  e.setUint32(12, cdLen, true); e.setUint32(16, off, true);
  return new Blob([...parts, ...cd, new Uint8Array(e.buffer)]);
}
// .docx: the text of the body, headers, footers, notes and comments (<w:t>); .odt: the text of
// content.xml and styles.xml. Everything else (pictures, styles, layout) is copied as it was.
async function cleanZip(b, o, st, kind) {
  if (typeof DecompressionStream === 'undefined') throw new Error('this browser can\'t open .' + kind + ' files: update it, or use Chrome, Edge, Firefox or Safari 16.4+');
  const list = readZip(b);
  const want = kind === 'docx' ? /^word\/(document|header\d*|footer\d*|footnotes|endnotes|comments)\.xml$/ : /^(content|styles)\.xml$/;
  const T = kind === 'docx' ? /(<w:t(?:\s[^>]*)?>)([^<]*)(<\/w:t>)/g : null;
  const xml = [];
  for (const f of list) if (want.test(f.name)) xml.push([f, new TextDecoder().decode(await unzipOne(f))]);
  if (!xml.length) throw new Error(kind === 'docx' ? 'no Word text inside: is it a .docx?' : 'no text inside: is it an .odt?');
  // the share of Latin letters, over all the text
  let sample = '';
  for (const [, x] of xml) { if (T) x.replace(T, (m, a, t) => { if (sample.length < 400000) sample += t + ' '; return m; }); else sample += x.replace(/<[^>]*>/g, ' ').slice(0, 400000); }
  const ctx = { st, latin: latinShare(sample), esc: escXml, nl: ' ' };
  let changed = 0;
  for (const [f, x] of xml) {
    const y = T ? x.replace(T, (m, a, t, z) => a + cleanNode(t, o, ctx, false) + z) : cleanMarkup(x, o, ctx, false);
    if (y === x) continue;
    const u = new TextEncoder().encode(y);
    f.crc = crc32(u); f.usize = u.length; f.method = 8; f.data = await pipe(u, new CompressionStream('deflate-raw'));
    changed++;
  }
  return changed ? writeZip(list) : null;
}

// ---------------------------------------------------------------- the entry points
const total = st => Object.values(st).reduce((a, b) => a + b, 0);

// A pasted text: -> { text, st, marks }
function text(s, o, withMarks) {
  const st = {}, marks = withMarks ? [] : null;
  let t = clean(s, o, { st, latin: latinShare(s), nl: '\n', marks });
  if (o.md) t = unMarkdown(t, st);
  return { text: t, st, marks };
}

const EXTS = ['txt', 'text', 'md', 'markdown', 'csv', 'tsv', 'srt', 'vtt', 'sub', 'log', 'tex', 'html', 'htm', 'xml', 'svg', 'json', 'docx', 'odt'];
const extOf = n => (n.match(/\.([^./]+)$/) || [, ''])[1].toLowerCase();

// A file: -> { blob or null (nothing to change), st, note }
async function file(name, b, o) {
  const ext = extOf(name), st = {};
  if (ext === 'docx' || ext === 'odt') return { blob: await cleanZip(b, o, st, ext), st };
  if (!EXTS.includes(ext)) throw new Error('.' + (ext || '?') + ' files are not supported: ' + EXTS.map(x => '.' + x).join(' '));
  const { t, bom, ansi } = decode(b);
  const ctx = { st, latin: latinShare(t), nl: '\n' };
  let y;
  if (ext === 'html' || ext === 'htm') y = cleanMarkup(t, o, ctx, true);
  else if (ext === 'xml' || ext === 'svg') y = cleanMarkup(t, o, ctx, false);
  else if (ext === 'csv' || ext === 'tsv') y = cleanCsv(t, o, ctx, ext === 'tsv' ? '\t' : ',');
  else if (ext === 'json') y = cleanJson(t, o, ctx);
  else { y = clean(t, o, ctx); if (o.md && ext !== 'md' && ext !== 'markdown') y = unMarkdown(y, st); }
  if (y === t) return { blob: null, st };
  const type = { csv: 'text/csv', tsv: 'text/tab-separated-values', json: 'application/json', html: 'text/html', htm: 'text/html', xml: 'application/xml', svg: 'image/svg+xml', md: 'text/markdown' }[ext] || 'text/plain';
  return { blob: new Blob([encode(y, bom)], { type: type + ';charset=utf-8' }), st, note: ansi ? 'saved as UTF-8 (it was Windows-1252)' : '' };
}

return { text, file, KINDS, total, EXTS, extOf };
})();
