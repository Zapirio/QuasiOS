// Library: reading what is put on the shelf. Saved web pages (.mhtml from Chrome, .webarchive
// from Safari, .html), PDFs, books (.epub), AI chats (the export of ChatGPT or Claude, or a
// saved chat page), Markdown and text. Everything is done here, on the phone or computer.
// What is shown is always rebuilt from a short list of safe tags (clean()): a saved page can't
// run anything in the app.
// Copyright 2026 Zapirio. Licensed under the Apache License, Version 2.0.
'use strict';

const esc = s => String(s == null ? '' : s).replace(/[&<>"']/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));

// ---------- bytes ----------
function bin(u8) {                        // bytes -> a string with one character per byte
  let s = '';
  for (let i = 0; i < u8.length; i += 32768) s += String.fromCharCode.apply(null, u8.subarray(i, i + 32768));
  return s;
}
function unbin(s) { const u = new Uint8Array(s.length); for (let i = 0; i < s.length; i++) u[i] = s.charCodeAt(i) & 255; return u; }
function decode(u8, cs) { try { return new TextDecoder(cs || 'utf-8').decode(u8); } catch (e) { return new TextDecoder('utf-8').decode(u8); } }
const dataURL = blob => new Promise((y, n) => { const r = new FileReader(); r.onload = () => y(r.result); r.onerror = () => n(r.error); r.readAsDataURL(blob); });

// ---------- ZIP (books, the AI exports): read in place, only what is needed ----------
async function unzip(blob) {
  const tailN = Math.min(blob.size, 65558 + 20);
  const tail = new Uint8Array(await blob.slice(blob.size - tailN).arrayBuffer());
  const dv = new DataView(tail.buffer);
  let e = -1;
  for (let i = tail.length - 22; i >= 0; i--) if (dv.getUint32(i, true) === 0x06054b50) { e = i; break; }
  if (e < 0) throw new Error('not a ZIP file');
  let count = dv.getUint16(e + 10, true), cdSize = dv.getUint32(e + 12, true), cdOff = dv.getUint32(e + 16, true);
  if ((cdOff === 0xffffffff || count === 0xffff) && e >= 20 && dv.getUint32(e - 20, true) === 0x07064b50) {   // ZIP64
    const at = Number(dv.getBigUint64(e - 12, true));
    const z = new DataView(await blob.slice(at, at + 56).arrayBuffer());
    count = Number(z.getBigUint64(32, true)); cdSize = Number(z.getBigUint64(40, true)); cdOff = Number(z.getBigUint64(48, true));
  }
  const cd = new DataView(await blob.slice(cdOff, cdOff + cdSize).arrayBuffer());
  const files = new Map(), td = new TextDecoder();
  for (let p = 0, k = 0; k < count && p + 46 <= cd.byteLength; k++) {
    if (cd.getUint32(p, true) !== 0x02014b50) break;
    const method = cd.getUint16(p + 10, true), nl = cd.getUint16(p + 28, true), xl = cd.getUint16(p + 30, true), cl = cd.getUint16(p + 32, true);
    let cs = cd.getUint32(p + 20, true), us = cd.getUint32(p + 24, true), off = cd.getUint32(p + 42, true);
    const name = td.decode(new Uint8Array(cd.buffer, p + 46, nl));
    for (let x = p + 46 + nl; x + 4 <= p + 46 + nl + xl;) {        // ZIP64 sizes
      const id = cd.getUint16(x, true), sz = cd.getUint16(x + 2, true);
      if (id === 1) { let q = x + 4; if (us === 0xffffffff) { us = Number(cd.getBigUint64(q, true)); q += 8; } if (cs === 0xffffffff) { cs = Number(cd.getBigUint64(q, true)); q += 8; } if (off === 0xffffffff) off = Number(cd.getBigUint64(q, true)); }
      x += 4 + sz;
    }
    if (!name.endsWith('/')) files.set(name, { method, cs, us, off });
    p += 46 + nl + xl + cl;
  }
  async function get(name) {
    const f = files.get(name);
    if (!f) throw new Error('missing in the ZIP: ' + name);
    const h = new DataView(await blob.slice(f.off, f.off + 30).arrayBuffer());
    const start = f.off + 30 + h.getUint16(26, true) + h.getUint16(28, true);
    const raw = blob.slice(start, start + f.cs);
    if (f.method === 0) return new Uint8Array(await raw.arrayBuffer());
    if (f.method !== 8) throw new Error('unknown compression in the ZIP');
    return new Uint8Array(await new Response(raw.stream().pipeThrough(new DecompressionStream('deflate-raw'))).arrayBuffer());
  }
  const find = name => { if (files.has(name)) return name; const l = name.toLowerCase(); for (const k of files.keys()) if (k.toLowerCase() === l) return k; return null; };
  return { names: [...files.keys()], files, get, find };
}

// ---------- saved pages ----------
// .mhtml (Chrome's "Download page", "Save as: single file"): the page and its pictures in one text file
function parseMhtml(u8) {
  const s = bin(u8);
  const hEnd = s.search(/\r?\n\r?\n/);
  const heads = h => {
    const o = {};
    h.replace(/\r?\n[ \t]+/g, ' ').split(/\r?\n/).forEach(l => { const i = l.indexOf(':'); if (i > 0) o[l.slice(0, i).trim().toLowerCase()] = l.slice(i + 1).trim(); });
    return o;
  };
  const top = heads(s.slice(0, hEnd));
  const bm = /boundary="?([^";]+)"?/i.exec(top['content-type'] || '');
  if (!bm) throw new Error('not a saved web page (MHTML)');
  const parts = s.split('--' + bm[1]);
  const res = new Map();
  let main = null;
  for (let i = 1; i < parts.length; i++) {
    let p = parts[i];
    if (p.startsWith('--')) break;
    p = p.replace(/^\r?\n/, '');
    const m = /\r?\n\r?\n/.exec(p);
    if (!m) continue;
    const h = heads(p.slice(0, m.index));
    let body = p.slice(m.index + m[0].length).replace(/\r?\n$/, '');
    const cte = (h['content-transfer-encoding'] || '').toLowerCase();
    if (cte === 'quoted-printable') body = body.replace(/=\r?\n/g, '').replace(/=([0-9A-Fa-f]{2})/g, (x, c) => String.fromCharCode(parseInt(c, 16)));
    else if (cte === 'base64') { try { body = atob(body.replace(/\s+/g, '')); } catch (e) { continue; } }
    const ct = h['content-type'] || '', type = ct.split(';')[0].trim().toLowerCase();
    const cs = (/charset="?([^";]+)"?/i.exec(ct) || [])[1];
    const loc = h['content-location'] || '', cid = (h['content-id'] || '').replace(/^<|>$/g, '');
    if (!main && type === 'text/html') { main = { html: decode(unbin(body), cs), base: loc }; continue; }
    const r = { type, data: body };
    if (loc) res.set(loc, r);
    if (cid) res.set('cid:' + cid, r);
  }
  if (!main) throw new Error('no page inside this file');
  return { html: main.html, base: main.base || top['snapshot-content-location'] || '', res };
}

// .webarchive (Safari: Share > Options > Web Archive): an Apple "binary plist"
function bplist(u8) {
  if (bin(u8.subarray(0, 8)) !== 'bplist00') throw new Error('not a Safari web archive');
  const n = u8.length, os = u8[n - 26], rs = u8[n - 25];
  const int = (p, k) => { let v = 0; for (let i = 0; i < k; i++) v = v * 256 + u8[p + i]; return v; };
  const num = int(n - 24, 8), topI = int(n - 16, 8), tab = int(n - 8, 8);
  const offs = []; for (let i = 0; i < num; i++) offs.push(int(tab + i * os, os));
  const seen = new Set();
  function obj(i) {
    if (seen.has(i)) throw new Error('broken web archive');
    seen.add(i);
    try {
      let p = offs[i];
      const m = u8[p], t = m >> 4;
      let c = m & 15;
      p++;
      const len = () => { if (c !== 15) return; const k = 1 << (u8[p] & 15); c = int(p + 1, k); p += 1 + k; };
      switch (t) {
        case 0: return c === 8 ? false : c === 9 ? true : null;
        case 1: return int(p, 1 << c);
        case 2: return 0;
        case 3: return 0;
        case 4: len(); return u8.subarray(p, p + c);
        case 5: len(); return bin(u8.subarray(p, p + c));
        case 6: { len(); let s = ''; for (let k = 0; k < c; k++) s += String.fromCharCode(u8[p + 2 * k] * 256 + u8[p + 2 * k + 1]); return s; }
        case 8: return int(p, c + 1);
        case 10: { len(); const a = []; for (let k = 0; k < c; k++) a.push(obj(int(p + k * rs, rs))); return a; }
        case 13: { len(); const o = {}; for (let k = 0; k < c; k++) o[obj(int(p + k * rs, rs))] = obj(int(p + (c + k) * rs, rs)); return o; }
        default: return null;
      }
    } finally { seen.delete(i); }
  }
  return obj(topI);
}
function parseWebarchive(u8) {
  const a = bplist(u8), m = a && a.WebMainResource;
  if (!m || !m.WebResourceData) throw new Error('no page inside this web archive');
  const res = new Map();
  const add = list => (list || []).forEach(r => { if (r && r.WebResourceURL && r.WebResourceData) res.set(r.WebResourceURL, { type: (r.WebResourceMIMEType || '').toLowerCase(), data: r.WebResourceData }); });
  add(a.WebSubresources);
  (a.WebSubframeArchives || []).forEach(f => add(f && f.WebSubresources));
  return { html: decode(m.WebResourceData, m.WebResourceTextEncodingName), base: m.WebResourceURL || '', res };
}

// ---------- safe HTML: only these tags and attributes are kept, everything else is dropped ----------
const KEEP = new Set(('p br hr h1 h2 h3 h4 h5 h6 b strong i em u s del ins mark small sub sup a img figure figcaption ul ol li dl dt dd ' +
  'blockquote pre code kbd samp var table thead tbody tfoot tr th td caption div span section article header footer details summary ' +
  'time abbr cite q dfn bdi ruby rt rp center big tt wbr').split(' '));
const DROP = new Set(('script style noscript template iframe frame frameset object embed applet form input button select textarea option ' +
  'optgroup label fieldset legend nav svg math canvas video audio source track map area link meta head title base dialog menu aside ' +
  'picture portal slot').split(' '));
const CLASSES = new Set(['msg', 'user', 'ai', 'who', 'lede']);
function safeURL(u, base, kinds) {
  u = (u || '').trim();
  if (!u) return '';
  if (/^data:image\/(png|jpe?g|gif|webp|avif|bmp|svg\+xml)[;,]/i.test(u)) return kinds.data ? u : '';
  if (/^blob:/i.test(u)) return kinds.blob ? u : '';
  try { const x = new URL(u, base || undefined); return /^(https?|mailto):$/.test(x.protocol) ? x.href : ''; } catch (e) { return ''; }
}
// src: a parsed node (from DOMParser: nothing in it runs). -> a new fragment of this document.
// opt: base (to make links whole), img(el) -> the picture's address or '' (to drop it), link(href) -> '' or the link
function clean(src, opt) {
  opt = opt || {};
  const out = document.createDocumentFragment();
  let budget = 200000;                     // elements, against a page made to hang the phone
  const walk = (node, to, depth) => {
    for (let c = node.firstChild; c; c = c.nextSibling) {
      if (--budget < 0) return;
      if (c.nodeType === 3) { to.appendChild(document.createTextNode(c.data)); continue; }
      if (c.nodeType !== 1) continue;
      const tag = (c.localName || '').toLowerCase();
      if (DROP.has(tag) || c.hasAttribute('hidden')) continue;
      if (!KEEP.has(tag) || depth > 60) { walk(c, to, depth); continue; }
      const el = document.createElement(tag);
      if (tag === 'img') {
        const s = opt.img ? opt.img(c) : safeURL(c.getAttribute('src'), opt.base, { data: 1, blob: 1 });
        if (!s) continue;
        el.src = s;
        el.loading = 'lazy';
        const alt = c.getAttribute('alt'); if (alt) el.alt = alt.slice(0, 300);
        const w = +c.getAttribute('width'), h = +c.getAttribute('height');
        if (w > 0 && h > 0 && w < 9999 && h < 9999) { el.width = w; el.height = h; }
      } else if (tag === 'a') {
        const href = c.getAttribute('href') || '';
        const h = opt.link ? opt.link(href) : href.startsWith('#x-') ? href : href.startsWith('#') ? '#x-' + href.slice(1) : safeURL(href, opt.base, {});
        if (h) el.setAttribute('href', h);
      }
      if (tag === 'td' || tag === 'th') for (const a of ['colspan', 'rowspan']) { const v = parseInt(c.getAttribute(a), 10); if (v > 1 && v < 100) el.setAttribute(a, v); }
      if (tag === 'ol') { const v = parseInt(c.getAttribute('start'), 10); if (v > 1 && v < 1e6) el.setAttribute('start', v); }
      if (tag === 'details' && c.hasAttribute('open')) el.open = true;
      const id = c.getAttribute('id') || c.getAttribute('name');
      if (id && /^[\w:.-]{1,80}$/.test(id)) el.id = id.startsWith('x-') ? id : 'x-' + id;                 // never one of the app's own ids
      const cl = (c.getAttribute('class') || '').split(/\s+/).filter(k => CLASSES.has(k));
      if (cl.length) el.className = cl.join(' ');
      const lang = c.getAttribute('lang') || c.getAttribute('xml:lang'), dir = c.getAttribute('dir');
      if (lang && /^[\w-]{2,20}$/.test(lang)) el.lang = lang;
      if (dir === 'rtl' || dir === 'ltr') el.dir = dir;
      walk(c, el, depth + 1);
      if (tag === 'a' || tag === 'span' || tag === 'div') { if (!el.firstChild && !el.id) continue; }
      to.appendChild(el);
    }
  };
  walk(src, out, 0);
  return out;
}
const html2frag = (h, opt) => clean(new DOMParser().parseFromString('<!doctype html><body>' + h, 'text/html').body, opt);
const fragHTML = f => { const d = document.createElement('div'); d.appendChild(f); return d.innerHTML; };

// ---------- Markdown (AI chats, .md files): the common parts ----------
function mdInline(s) {
  const keep = [];
  const put = h => '\u0001' + (keep.push(h) - 1) + '\u0002';
  s = s.replace(/`([^`\n]+)`/g, (m, c) => put('<code>' + esc(c) + '</code>'));
  s = s.replace(/!\[([^\]]*)\]\(([^)\s]+)[^)]*\)/g, (m, a, u) => /^(https?:|data:image\/)/i.test(u) ? put('<img alt="' + esc(a) + '" src="' + esc(u) + '">') : put(esc(a)));
  s = s.replace(/\[([^\]\n]+)\]\(([^)\s]+)[^)]*\)/g, (m, t, u) => /^(https?:|mailto:)/i.test(u) ? put('<a href="' + esc(u) + '">') + t + put('</a>') : t);
  s = s.replace(/(^|[\s(])(https?:\/\/[^\s<>)\]]+[^\s<>)\].,;:!?'"])/g, (m, a, u) => a + put('<a href="' + esc(u) + '">' + esc(u) + '</a>'));
  s = esc(s);
  s = s.replace(/\*\*(?=\S)([\s\S]*?\S)\*\*/g, '<b>$1</b>').replace(/(^|[^\w])__(?=\S)([\s\S]*?\S)__(?![\w])/g, '$1<b>$2</b>');
  s = s.replace(/(^|[^*\w])\*(?=[^\s*])([^*\n]*?[^\s*])\*(?![*\w])/g, '$1<i>$2</i>').replace(/(^|[^\w])_(?=\S)([^_\n]*?\S)_(?![\w])/g, '$1<i>$2</i>');
  s = s.replace(/~~(?=\S)([\s\S]*?\S)~~/g, '<s>$1</s>');
  return s.replace(/\u0001(\d+)\u0002/g, (m, k) => keep[k]);
}
function md(src, depth) {
  depth = depth || 0;
  const L = String(src).replace(/\r\n?/g, '\n').replace(/\t/g, '    ').split('\n');
  let i = 0, out = '';
  const isList = l => /^\s*([-*+]|\d{1,9}[.)])\s+/.test(l);
  const isBreak = l => /^\s*(```|~~~|#{1,6}\s|>|([-*_])(\s*\2){2,}\s*$)/.test(l) || isList(l);
  const ind = l => l.match(/^ */)[0].length;
  const cells = l => l.trim().replace(/^\|/, '').replace(/\|$/, '').split(/(?<!\\)\|/).map(c => mdInline(c.trim()));
  while (i < L.length) {
    const l = L[i];
    let m;
    if (!l.trim()) { i++; continue; }
    if ((m = /^\s*(```+|~~~+)\s*([\w+#.-]*)/.exec(l))) {
      const f = m[1], code = [];
      for (i++; i < L.length && !L[i].trim().startsWith(f); i++) code.push(L[i]);
      i++;
      out += '<pre><code>' + esc(code.join('\n')) + '</code></pre>';
      continue;
    }
    if ((m = /^\s*(#{1,6})\s+(.*?)\s*#*\s*$/.exec(l))) { out += '<h' + m[1].length + '>' + mdInline(m[2]) + '</h' + m[1].length + '>'; i++; continue; }
    if (/^\s*([-*_])(\s*\1){2,}\s*$/.test(l)) { out += '<hr>'; i++; continue; }
    if (/^\s*>/.test(l)) {
      const q = [];
      while (i < L.length && L[i].trim() && /^\s*>/.test(L[i])) q.push(L[i++].replace(/^\s*> ?/, ''));
      out += '<blockquote>' + (depth < 8 ? md(q.join('\n'), depth + 1) : esc(q.join('\n'))) + '</blockquote>';
      continue;
    }
    if (l.includes('|') && i + 1 < L.length && /^\s*\|?\s*:?-{2,}:?\s*(\|\s*:?-{1,}:?\s*)*\|?\s*$/.test(L[i + 1]) && L[i + 1].includes('-')) {
      let t = '<table><thead><tr>' + cells(l).map(c => '<th>' + c + '</th>').join('') + '</tr></thead><tbody>';
      for (i += 2; i < L.length && L[i].includes('|') && L[i].trim(); i++) t += '<tr>' + cells(L[i]).map(c => '<td>' + c + '</td>').join('') + '</tr>';
      out += t + '</tbody></table>';
      continue;
    }
    if (isList(l)) {
      const base = ind(l), ordered = /^\s*\d/.test(l);
      const start = ordered ? parseInt(l, 10) : 1;
      const items = [];
      while (i < L.length) {
        const x = L[i];
        if (isList(x) && ind(x) <= base + 1) { items.push([x.replace(/^\s*([-*+]|\d{1,9}[.)])\s+/, '')]); i++; continue; }
        if (!x.trim()) { if (i + 1 < L.length && L[i + 1].trim() && (ind(L[i + 1]) > base || (isList(L[i + 1]) && ind(L[i + 1]) <= base + 1))) { items[items.length - 1].push(''); i++; continue; } break; }
        if (ind(x) > base || !isBreak(x)) { items[items.length - 1].push(x.slice(Math.min(ind(x), base + 2))); i++; continue; }
        break;
      }
      out += (ordered ? '<ol' + (start > 1 ? ' start="' + start + '"' : '') + '>' : '<ul>') +
        items.map(it => { const b = it.join('\n'); return '<li>' + (depth < 8 && /\n/.test(b) ? md(b, depth + 1).replace(/^<p>([\s\S]*?)<\/p>/, '$1') : mdInline(b)) + '</li>'; }).join('') +
        (ordered ? '</ol>' : '</ul>');
      continue;
    }
    const p = [];
    while (i < L.length && L[i].trim() && !(p.length && isBreak(L[i]))) p.push(L[i++].trim());
    out += '<p>' + p.map(mdInline).join('<br>') + '</p>';
  }
  return out;
}

// ---------- pictures: kept inside the article, made smaller when they are big ----------
async function shrink(blob, maxW) {
  maxW = maxW || 1400;
  if (/svg/.test(blob.type)) return blob.size < 400000 ? blob : null;
  let bmp;
  try { bmp = await createImageBitmap(blob); } catch (e) { return /^image\//.test(blob.type) && blob.size < 2e6 ? blob : null; }
  if (bmp.width < 3 || bmp.height < 3) return null;                   // tracking dots
  const k = Math.min(1, maxW / bmp.width);
  if (k === 1 && blob.size < 180000 && /^image\/(jpeg|png|gif|webp)$/.test(blob.type)) return blob;
  if (/gif/.test(blob.type) && blob.size < 1.5e6 && k === 1) return blob;
  const c = document.createElement('canvas');
  c.width = Math.max(1, Math.round(bmp.width * k)); c.height = Math.max(1, Math.round(bmp.height * k));
  const g = c.getContext('2d');
  g.fillStyle = '#fff'; g.fillRect(0, 0, c.width, c.height);
  g.drawImage(bmp, 0, 0, c.width, c.height);
  bmp.close && bmp.close();
  const j = await new Promise(y => c.toBlob(y, 'image/jpeg', 0.82));
  return j && (j.size < blob.size || k < 1) ? j : blob;
}
async function coverOf(blob) {                                       // a small picture for the shelf
  try {
    const bmp = await createImageBitmap(blob);
    const k = Math.min(1, 240 / bmp.width, 340 / bmp.height);
    const c = document.createElement('canvas');
    c.width = Math.max(1, Math.round(bmp.width * k)); c.height = Math.max(1, Math.round(bmp.height * k));
    const g = c.getContext('2d'); g.fillStyle = '#fff'; g.fillRect(0, 0, c.width, c.height); g.drawImage(bmp, 0, 0, c.width, c.height);
    if (bmp.width < 60 || bmp.height < 60) return null;
    return await new Promise(y => c.toBlob(y, 'image/jpeg', 0.75));
  } catch (e) { return null; }
}

// ---------- AI chats ----------
const AIS = [[/(^|\.)chatgpt\.com$|(^|\.)openai\.com$/, 'ChatGPT'], [/(^|\.)claude\.ai$/, 'Claude'], [/(^|\.)gemini\.google\.com$/, 'Gemini'],
  [/copilot\.microsoft\.com$/, 'Copilot'], [/(^|\.)perplexity\.ai$/, 'Perplexity'], [/deepseek\.com$/, 'DeepSeek'], [/(^|\.)grok\.com$/, 'Grok'], [/mistral\.ai$/, 'Le Chat']];
const aiOf = host => { for (const [r, n] of AIS) if (r.test(host)) return n; return ''; };
// a chat page saved from the browser: its messages, if the site is known
function chatMsgs(doc, ai) {
  const pick = (sel, who) => [...doc.querySelectorAll(sel)].filter(e => !e.parentElement || !e.parentElement.closest(sel)).map(e => ({ e, who: who(e) }));
  let m = [];
  if (ai === 'ChatGPT') m = pick('[data-message-author-role]', e => e.getAttribute('data-message-author-role')).filter(x => x.who === 'user' || x.who === 'assistant')
    .map(x => ({ who: x.who === 'user' ? 'user' : 'ai', e: x.e.querySelector('.markdown') || x.e }));
  else if (ai === 'Claude') m = pick('[data-testid="user-message"], .font-claude-response, .font-claude-message', e => e.matches('[data-testid="user-message"]') ? 'user' : 'ai');
  else if (ai === 'Gemini') m = pick('user-query, model-response', e => e.localName === 'user-query' ? 'user' : 'ai')
    .map(x => ({ who: x.who, e: x.e.querySelector(x.who === 'user' ? '.query-text' : 'message-content') || x.e }));
  return m;
}
function chatHTML(msgs, ai) {           // msgs: [{who: 'user'|'ai', html}]
  return msgs.map(x => '<div class="msg ' + x.who + '"><p class="who">' + (x.who === 'user' ? 'You' : esc(ai || 'AI')) + '</p>' + x.html + '</div>').join('');
}
// the export of ChatGPT (Settings > Data controls > Export) or Claude (Settings > Privacy > Export):
// conversations.json. -> [{key, ai, title, date (ms), n (messages), msgs()}]
function chatsOf(list) {
  if (!Array.isArray(list)) list = list && Array.isArray(list.conversations) ? list.conversations : [];
  const out = [];
  for (const c of list) {
    if (!c || typeof c !== 'object') continue;
    if (c.mapping && typeof c.mapping === 'object') {                 // ChatGPT: a tree, the shown branch ends at current_node
      const map = c.mapping, path = [];
      let id = c.current_node;
      if (!id || !map[id]) { let best = 0; for (const k in map) { const t = map[k].message && map[k].message.create_time || 0; if (t >= best) { best = t; id = k; } } }
      for (let g = 0; id && map[id] && g < 100000; g++) { path.push(map[id]); id = map[id].parent; }
      path.reverse();
      const msgs = () => path.map(n => n.message).filter(m => m && m.author && (m.author.role === 'user' || m.author.role === 'assistant') && m.content &&
        !(m.metadata && (m.metadata.is_visually_hidden_from_conversation || m.metadata.is_user_system_message))).map(m => {
        const ct = m.content.content_type;
        let t = '';
        if (ct === 'text' || ct === 'multimodal_text') t = (m.content.parts || []).map(p => typeof p === 'string' ? p : p && p.content_type === 'image_asset_pointer' ? '*[picture]*' : p && typeof p.text === 'string' ? p.text : '').filter(Boolean).join('\n\n');
        else if (ct === 'code' && m.author.role === 'assistant') return null;
        else if (typeof m.content.text === 'string') t = m.content.text;
        return t.trim() ? { who: m.author.role === 'user' ? 'user' : 'ai', text: t } : null;
      }).filter(Boolean);
      const n = path.filter(x => x.message && x.message.author && (x.message.author.role === 'user' || x.message.author.role === 'assistant')).length;
      out.push({ key: 'chatgpt:' + (c.conversation_id || c.id || c.create_time), ai: 'ChatGPT', title: c.title || 'Chat', date: (c.create_time || 0) * 1000, n, msgs });
    } else if (Array.isArray(c.chat_messages)) {                       // Claude
      const msgs = () => c.chat_messages.map(m => {
        let t = Array.isArray(m.content) ? m.content.filter(x => x && x.type === 'text' && typeof x.text === 'string').map(x => x.text).join('\n\n') : '';
        if (!t.trim()) t = m.text || '';
        const files = [...(m.attachments || []), ...(m.files || [])].map(f => f && (f.file_name || f.name)).filter(Boolean);
        if (files.length) t += '\n\n*' + files.map(f => '📎 ' + f).join(', ') + '*';
        return t.trim() ? { who: m.sender === 'human' ? 'user' : 'ai', text: t } : null;
      }).filter(Boolean);
      out.push({ key: 'claude:' + (c.uuid || c.created_at), ai: 'Claude', title: c.name || 'Chat', date: Date.parse(c.created_at) || 0, n: c.chat_messages.length, msgs });
    }
  }
  return out.sort((a, b) => b.date - a.date);
}

// ---------- EPUB books ----------
const xmlDoc = s => { const d = new DOMParser().parseFromString(s, 'application/xml'); if (d.getElementsByTagName('parsererror').length) throw new Error('broken book (XML)'); return d; };
const tagsNS = (d, n) => [...d.getElementsByTagNameNS('*', n)];
function joinPath(dir, rel) {
  try { return decodeURIComponent(new URL(rel, 'http://b/' + dir).pathname.slice(1)); } catch (e) { return dir + rel; }
}
async function epubOpen(blob) {
  const z = await unzip(blob);
  const td = new TextDecoder();
  const cf = z.find('META-INF/container.xml');
  if (!cf) throw new Error('not an EPUB book');
  const rf = tagsNS(xmlDoc(td.decode(await z.get(cf))), 'rootfile')[0];
  const opfPath = rf && rf.getAttribute('full-path');
  if (!opfPath || !z.find(opfPath)) throw new Error('broken book: no OPF');
  const opf = xmlDoc(td.decode(await z.get(z.find(opfPath))));
  const dir = opfPath.includes('/') ? opfPath.replace(/[^/]*$/, '') : '';
  const txt = n => { const e = tagsNS(opf, n)[0]; return e ? e.textContent.trim() : ''; };
  const man = {};
  tagsNS(opf, 'item').forEach(it => { man[it.getAttribute('id')] = { href: joinPath(dir, it.getAttribute('href') || ''), type: it.getAttribute('media-type') || '', props: it.getAttribute('properties') || '' }; });
  const spine = tagsNS(opf, 'itemref').map(r => man[r.getAttribute('idref')]).filter(x => x && /html|xml/.test(x.type)).map(x => x.href).filter(h => z.find(h));
  let cover = Object.values(man).find(x => /cover-image/.test(x.props));
  if (!cover) { const m = tagsNS(opf, 'meta').find(m => m.getAttribute('name') === 'cover'); if (m) cover = man[m.getAttribute('content')]; }
  if (!cover) cover = Object.values(man).find(x => /^image\//.test(x.type) && /cover/i.test(x.href));
  const toc = [];
  try {
    const nav = Object.values(man).find(x => /\bnav\b/.test(x.props));
    if (nav && z.find(nav.href)) {
      const d = new DOMParser().parseFromString(td.decode(await z.get(z.find(nav.href))), 'application/xhtml+xml');
      const n = tagsNS(d, 'nav').find(e => /toc/.test(e.getAttribute('epub:type') || e.getAttributeNS('http://www.idpf.org/2007/ops', 'type') || '')) || tagsNS(d, 'nav')[0];
      if (n) tagsNS(n, 'a').forEach(a => { const h = a.getAttribute('href'); if (h) toc.push({ t: a.textContent.trim().replace(/\s+/g, ' '), h: joinPath(nav.href.replace(/[^/]*$/, ''), h) }); });
    }
    if (!toc.length) {
      const ncx = Object.values(man).find(x => /ncx/.test(x.type));
      if (ncx && z.find(ncx.href)) {
        const d = xmlDoc(td.decode(await z.get(z.find(ncx.href))));
        tagsNS(d, 'navPoint').forEach(p => { const l = tagsNS(p, 'text')[0], c = tagsNS(p, 'content')[0]; if (l && c) toc.push({ t: l.textContent.trim(), h: joinPath(ncx.href.replace(/[^/]*$/, ''), c.getAttribute('src') || '') }); });
      }
    }
  } catch (e) {}
  return { z, title: txt('title'), by: txt('creator'), date: txt('date'), lang: txt('language'), spine, toc, cover: cover && z.find(cover.href) ? z.find(cover.href) : null, man };
}
// one chapter of the book, cleaned, with its pictures. links to other chapters: '#ch<n>' or '#ch<n>:<id>'
async function epubChapter(book, i, urls) {
  const path = book.spine[i], here = path.replace(/[^/]*$/, '');
  const s = new TextDecoder().decode(await book.z.get(path));
  let d = new DOMParser().parseFromString(s, 'application/xhtml+xml');
  if (d.getElementsByTagName('parsererror').length) d = new DOMParser().parseFromString(s, 'text/html');
  const body = d.getElementsByTagName('body')[0] || d.documentElement;
  for (const svg of [...body.getElementsByTagNameNS('*', 'svg')]) {             // covers drawn as an SVG with a picture inside
    const im = svg.getElementsByTagNameNS('*', 'image')[0];
    const h = im && (im.getAttribute('href') || im.getAttributeNS('http://www.w3.org/1999/xlink', 'href'));
    if (h) { const img = d.createElementNS('http://www.w3.org/1999/xhtml', 'img'); img.setAttribute('src', h); svg.replaceWith(img); }
  }
  const imgs = [...body.getElementsByTagNameNS('*', 'img')];
  await Promise.all(imgs.map(async im => {
    const p = book.z.find(joinPath(here, im.getAttribute('src') || ''));
    if (!p) return;
    if (!urls.has(p)) { try { const u8 = await book.z.get(p); const t = (Object.values(book.man).find(x => x.href === p) || {}).type || ''; urls.set(p, URL.createObjectURL(new Blob([u8], { type: t }))); } catch (e) { return; } }
    im.setAttribute('data-u', urls.get(p));
  }));
  return clean(body, {
    img: el => el.getAttribute('data-u') || '',
    link: h => {
      if (!h) return '';
      if (/^(https?|mailto):/i.test(h)) return safeURL(h, '', {});
      const [f, frag] = h.split('#');
      const k = f ? book.spine.indexOf(joinPath(here, f)) : i;
      return k >= 0 ? '#ch' + k + (frag ? ':' + frag : '') : '';
    },
  });
}

// ---------- a saved page -> an article (or a chat) ----------
function metaOf(doc, names) {
  for (const n of names) { const e = doc.querySelector('meta[property="' + n + '"],meta[name="' + n + '"],meta[itemprop="' + n + '"]'); if (e && e.getAttribute('content')) return e.getAttribute('content').trim(); }
  return '';
}
// page: {html, base, res (Map address -> {type, data: bytes as string or Uint8Array})}, whole: keep all the page
// -> {kind, title, by, site, src, date (ms or 0), lang, body (HTML), cover (Blob or null), pics}
async function pageToItem(page, whole, files) {
  const doc = new DOMParser().parseFromString(page.html, 'text/html');
  let base = page.base || '';
  if (!/^https?:/i.test(base)) { const b = doc.querySelector('base[href]'); base = b && /^https?:/i.test(b.getAttribute('href')) ? b.getAttribute('href') : ''; }
  if (base) { doc.querySelectorAll('base').forEach(b => b.remove()); const b = doc.createElement('base'); b.href = base; doc.head.prepend(b); }
  let host = ''; try { host = new URL(base).hostname.replace(/^www\./, ''); } catch (e) {}
  const canon = (doc.querySelector('link[rel=canonical]') || {}).href || metaOf(doc, ['og:url']);
  const info = {
    title: metaOf(doc, ['og:title', 'twitter:title']) || (doc.title || '').trim(),
    site: metaOf(doc, ['og:site_name', 'application-name']) || host,
    by: metaOf(doc, ['author', 'article:author', 'parsely-author', 'dc.creator', 'DC.creator']),
    date: Date.parse(metaOf(doc, ['article:published_time', 'datePublished', 'pubdate', 'publishdate', 'date', 'dc.date', 'DC.date', 'citation_publication_date', 'og:updated_time'])) || 0,
    lang: (doc.documentElement.getAttribute('lang') || '').slice(0, 20),
    src: /^https?:/i.test(canon || '') ? canon : base,
  };
  const ai = aiOf(host);
  let kind = ai ? 'chat' : 'article', body = null;
  if (ai) {
    const msgs = chatMsgs(doc, ai);
    if (msgs.length) body = chatHTML(msgs.map(x => ({ who: x.who, html: x.e.innerHTML })), ai);
    info.site = ai;
    info.title = info.title.replace(/\s*[-|–]\s*(ChatGPT|Claude|Gemini|Copilot|Perplexity|DeepSeek|Grok)\s*$/i, '').replace(/^(ChatGPT|Claude|Gemini)\s*[-|–]\s*/i, '');
  }
  if (!body && !whole && typeof Readability === 'function') {
    try {
      const r = new Readability(doc.cloneNode(true), { charThreshold: 300, keepClasses: false }).parse();
      if (r && r.content && (r.length || 0) > 250) {
        body = r.content;
        info.title = r.title || info.title; info.by = r.byline || info.by; info.site = r.siteName || info.site;
        if (r.publishedTime && Date.parse(r.publishedTime)) info.date = Date.parse(r.publishedTime);
        if (r.lang) info.lang = r.lang;
      }
    } catch (e) {}
  }
  if (!body) body = doc.body ? doc.body.innerHTML : '';
  if (info.site && info.title) {                     // "Title - Site": the site is shown apart
    const t = info.title.replace(new RegExp('\\s*[-|–—:·]\\s*' + info.site.replace(/[.*+?^${}()|[\]\\]/g, '\\$&') + '\\s*$', 'i'), '');
    if (t.length > 3) info.title = t;
  }
  // the pictures: from the saved page if they are in it, else from the files picked with it, else left out
  const d2 = new DOMParser().parseFromString('<!doctype html><html><head>' + (base ? '<base href="' + esc(base) + '">' : '') + '</head><body>' + body, 'text/html');
  const res = page.res || new Map();
  const byName = new Map();
  (files || []).forEach(f => byName.set(f.name.toLowerCase(), f));
  const lookup = u => {
    if (!u) return null;
    if (res.has(u)) return res.get(u);
    let a = '';
    try { a = new URL(u, base || undefined).href; } catch (e) { return null; }
    if (res.has(a)) return res.get(a);
    const noHash = a.replace(/#.*$/, ''); if (res.has(noHash)) return res.get(noHash);
    try { const dec = decodeURI(a); if (res.has(dec)) return res.get(dec); } catch (e) {}
    const nm = decodeURIComponent((a.split(/[?#]/)[0].split('/').pop() || '')).toLowerCase();
    if (nm && byName.has(nm)) return { file: byName.get(nm) };
    return null;
  };
  let cover = null, pics = 0;
  const imgs = [...d2.querySelectorAll('img')];
  for (const im of imgs) {
    const cands = [im.getAttribute('src'), im.getAttribute('data-src'), im.getAttribute('data-lazy-src'), im.getAttribute('data-original')];
    const sets = [im.getAttribute('srcset'), im.getAttribute('data-srcset')];
    const pic = im.parentElement && im.parentElement.localName === 'picture' ? [...im.parentElement.querySelectorAll('source')].map(s => s.getAttribute('srcset')) : [];
    for (const s of sets.concat(pic)) if (s) s.split(/,\s+/).map(x => x.trim().split(/\s+/)[0]).reverse().forEach(x => cands.push(x));
    let blob = null;
    for (const c of cands) {
      if (!c) continue;
      if (/^data:image\//i.test(c)) { try { blob = await (await fetch(c)).blob(); } catch (e) {} if (blob) break; continue; }
      const r = lookup(c);
      if (r) { blob = r.file ? r.file : new Blob([typeof r.data === 'string' ? unbin(r.data) : r.data], { type: r.type || 'image/jpeg' }); break; }
    }
    im.removeAttribute('srcset'); im.removeAttribute('data-srcset');
    if (!blob) { im.remove(); continue; }
    const small = await shrink(blob);
    if (!small) { im.remove(); continue; }
    im.setAttribute('src', await dataURL(small));
    pics++;
    if (!cover) cover = await coverOf(small);
  }
  const frag = clean(d2.body, { base });
  if (!info.title) { const h = frag.querySelector && frag.querySelector('h1,h2'); info.title = h ? h.textContent.trim() : ''; }
  return { kind, ...info, body: fragHTML(frag), cover, pics };
}

// a page to keep on the card: whole by itself (it opens in any browser too), the facts in <meta>
function storedHTML(it) {
  const m = (n, v) => v ? '<meta name="library:' + n + '" content="' + esc(v) + '">\n' : '';
  const day = it.date ? new Date(it.date).toISOString().slice(0, 10) : '';
  return '<!doctype html>\n<html' + (it.lang ? ' lang="' + esc(it.lang) + '"' : '') + '><head><meta charset="utf-8">\n<meta name="viewport" content="width=device-width,initial-scale=1">\n' +
    '<title>' + esc(it.title) + '</title>\n' + m('kind', it.kind) + m('source', it.src) + m('site', it.site) + m('author', it.by) + m('date', day) +
    m('tags', (it.tags || []).join(', ')) + m('saved', new Date().toISOString()) + m('key', it.key) +
    '<style>body{max-width:44em;margin:2em auto;padding:0 1em;font:18px/1.6 Georgia,serif;color:#222}img{max-width:100%;height:auto}' +
    'pre{white-space:pre-wrap;background:#f4f4f4;padding:.6em}blockquote{border-left:3px solid #ccc;margin-left:0;padding-left:1em;color:#555}' +
    'table{border-collapse:collapse}td,th{border:1px solid #ccc;padding:.3em .5em}.msg{margin:1em 0;padding:.4em 1em;border-radius:10px;background:#f6f6f6}' +
    '.msg.user{background:#e8f0fe}.who{font:bold .8em sans-serif;color:#666;margin:.4em 0}</style>\n</head><body>\n' +
    '<header><h1>' + esc(it.title) + '</h1><p>' + [it.site, it.by, day].filter(Boolean).map(esc).join(' · ') +
    (it.src && /^https?:/.test(it.src) ? ' · <a href="' + esc(it.src) + '">source</a>' : '') + '</p></header>\n<article>\n' + it.body + '\n</article>\n</body></html>\n';
}
// a stored page -> {meta, frag}: what the reader shows (cleaned again: the file may have been changed)
function readStored(text, base) {
  const d = new DOMParser().parseFromString(text, 'text/html');
  const meta = {};
  d.querySelectorAll('meta[name^="library:"]').forEach(e => { meta[e.getAttribute('name').slice(8)] = e.getAttribute('content') || ''; });
  meta.title = meta.title || (d.title || '').trim();
  const art = meta.kind ? d.querySelector('body > article') : null;
  return { meta, root: art || d.body || d.documentElement, doc: d };
}
