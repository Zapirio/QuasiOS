// PDF Tools: a PDF to Word (.docx) or Excel (.xlsx). The text of each page (PDF.js: every
// piece with its place, size and font) is put back together: lines, paragraphs, titles,
// bold and italic, tables (pieces lined up in columns). It runs on the phone or PC.
// Pages that are pictures (scans) have no text: the OCR (Tesseract, in pt.js) reads them.
// Copyright 2026 Zapirio. Licensed under the Apache License, Version 2.0.

// ---------------------------------------------------------------- reading the pages
// -> { w, h, lines: [{ y, x0, x1, size, bold, runs: [{ t, b, i, size }], cells: [{ x0, x1, t, b }] }], chars, pics }
async function readPage(pdfjs, page) {
  const vp = page.getViewport({ scale: 1 });
  const tc = await page.getTextContent();
  let ops = null;
  try { ops = await page.getOperatorList(); } catch (e) {}   // loads the fonts (their names: bold, italic)
  const fontOf = {}, font = id => {
    if (id in fontOf) return fontOf[id];
    let n = '';
    try { const f = page.commonObjs.get(id); n = (f && (f.name || f.loadedName)) || ''; } catch (e) {}
    const st = tc.styles && tc.styles[id];
    n += ' ' + (st && st.fontFamily || '');
    return fontOf[id] = { b: /bold|black|heavy|semibold|demi/i.test(n), i: /italic|oblique/i.test(n) };
  };
  let pics = 0;
  if (ops && pdfjs.OPS) for (const fn of ops.fnArray) if (fn === pdfjs.OPS.paintImageXObject || fn === pdfjs.OPS.paintInlineImageXObject || fn === pdfjs.OPS.paintJpegXObject) pics++;
  const items = [];
  let chars = 0;
  for (const it of tc.items) {
    if (typeof it.str !== 'string' || !it.str.trim()) continue;
    const m = pdfjs.Util.transform(vp.transform, it.transform);
    if (Math.abs(m[1]) > Math.abs(m[0]) * 0.1) continue;          // turned text (margins, stamps): left out
    const size = Math.max(1, Math.hypot(m[2], m[3]));
    const w = it.width * (vp.transform[0] || 1) || it.str.length * size * 0.5;
    const f = font(it.fontName);
    items.push({ x: m[4], y: m[5], w: Math.abs(w), size, t: it.str, b: f.b, i: f.i });
    chars += it.str.trim().length;
  }
  return layout(items, vp.width, vp.height, chars, pics);
}
// pieces ({ x, y: baseline, w, size, t, b, i }, top-down page points) -> the page's lines
function layout(items, w, h, chars, pics) {
  // lines: pieces on the same baseline, left to right
  items.sort((a, b) => a.y - b.y || a.x - b.x);
  const lines = [];
  for (const it of items) {
    let L = null;
    for (let k = lines.length - 1; k >= 0 && k >= lines.length - 3; k--) if (Math.abs(lines[k].y - it.y) < Math.min(lines[k].size, it.size) * 0.45) { L = lines[k]; break; }
    if (!L) { L = { y: it.y, size: it.size, items: [] }; lines.push(L); }
    L.items.push(it); L.size = Math.max(L.size, it.size);
  }
  for (const L of lines) {
    L.items.sort((a, b) => a.x - b.x);
    L.x0 = L.items[0].x; L.x1 = Math.max(...L.items.map(i => i.x + i.w));
    L.runs = []; L.cells = [];
    let prev = null, cell = null;
    for (const it of L.items) {
      const gap = prev ? it.x - (prev.x + prev.w) : 0;
      let t = it.t;
      if (prev && gap > it.size * 0.15 && !/\s$/.test(prev.t) && !/^\s/.test(t)) t = ' ' + t;
      const r = L.runs[L.runs.length - 1];
      if (r && r.b === it.b && r.i === it.i && Math.abs(r.size - it.size) < 0.5) r.t += t; else L.runs.push({ t, b: it.b, i: it.i, size: it.size });
      if (!cell || gap > Math.max(it.size, prev.size) * 0.15) { cell = { x0: it.x, x1: it.x + it.w, t: it.t.trim(), b: it.b }; L.cells.push(cell); }
      else { cell.t += (gap > it.size * 0.15 ? ' ' : '') + it.t.trim(); cell.x1 = it.x + it.w; cell.b = cell.b && it.b; }
      prev = it;
    }
    L.text = L.runs.map(r => r.t).join('');
    L.bold = L.runs.every(r => r.b);
  }
  return { w, h, lines, chars, pics };
}

// Tables. A line is cut into pieces where its text doesn't touch (cells). Columns: the x ranges
// the cells of some rows cover, merged where they overlap or touch: a white channel through all
// the rows, even a narrow one, parts two columns (the words of one cell don't line up so in every row).
function columns(rows, size) {
  const iv = [];
  for (const r of rows) for (const c of r.cells) iv.push([c.x0, c.x1]);
  iv.sort((a, b) => a[0] - b[0]);
  const cols = [];
  for (const [a, b] of iv) { const l = cols[cols.length - 1]; if (l && a <= l[1] + size * 0.1) l[1] = Math.max(l[1], b); else cols.push([a, b]); }
  return cols;
}
// the column of each cell of a row (left to right, never going back, never across two
// columns), or null when the row doesn't fit these columns
function place(cols, cells) {
  const at = [];
  let last = -1;
  for (const c of cells) {
    const w = Math.max(1, c.x1 - c.x0);
    let best = -1, bo = 0, second = 0;
    cols.forEach(([a, b], i) => { const o = Math.min(b, c.x1) - Math.max(a, c.x0); if (o > bo) { second = bo; bo = o; best = i; } else if (o > second) second = o; });
    if (best < 0 || best < last || second > w * 0.3) return null;
    at.push(last = best);
  }
  return new Set(at).size >= 2 ? at : null;
}
const colOf = (cols, c) => { let best = 0, bo = -Infinity; cols.forEach(([a, b], i) => { const o = Math.min(b, c.x1) - Math.max(a, c.x0); if (o > bo) { bo = o; best = i; } }); return best; };
// a row's text per column
function rowCells(cols, l) {
  const at = place(cols, l.cells) || l.cells.map(c => colOf(cols, c)), out = cols.map(() => null);
  l.cells.forEach((c, k) => { const o = out[at[k]]; out[at[k]] = o ? { t: o.t + ' ' + c.t, b: o.b && c.b } : { t: c.t, b: c.b }; });
  return out;
}
// Runs of lines that are rows of one table: seeded by lines with a clear gap (1 em or more)
// between two cells, grown to the lines around them that fit the same columns (titles, totals).
function findTables(lines) {
  const out = [];
  // (not the gap after a list's bullet or number: "•   text" is a list, not two columns)
  const mark = c => (c.t + ' ').replace(BULLET, '') === '';
  const seed = l => l.cells.length >= 2 && l.cells.some((c, k) => k && c.x0 - l.cells[k - 1].x1 >= l.size && !(k === 1 && mark(l.cells[0])));
  let i = 0, done = 0;
  while (i < lines.length) {
    if (!seed(lines[i])) { i++; continue; }
    let j = i + 1;
    while (j < lines.length && seed(lines[j]) && lines[j].y - lines[j - 1].y < lines[j].size * 3.6) j++;   // rows with padded cells: up to 3.5 em apart
    const size = median(lines.slice(i, j).map(l => l.size));
    let cols = columns(lines.slice(i, j), size);
    if (j - i >= 2 && cols.length >= 2 && cols.length <= 30 && lines.slice(i, j).every(l => place(cols, l.cells))) {
      let a = i, b = j;
      const near = (p, q) => Math.abs(lines[q].y - lines[p].y) < Math.max(lines[q].size * 2.6, Math.min(lines[q].size * 3.6, (lines[b - 1].y - lines[a].y) / Math.max(1, b - 1 - a) * 1.2));   // the table's own row pitch
      // a line around fits when its cells go in the columns and don't join two of them
      const fits = (q, from, to) => lines[q].cells.length >= 2 && place(cols, lines[q].cells) && columns(lines.slice(from, to), size).length === cols.length;
      for (;;) {                               // grow upwards and downwards
        let grew = false;
        if (a - 1 >= done && near(a, a - 1) && fits(a - 1, a - 1, b)) { a--; grew = true; }
        if (b < lines.length && near(b - 1, b) && fits(b, a, b + 1)) { b++; grew = true; }
        if (!grew) break;
      }
      const grown = columns(lines.slice(a, b), size);
      if (grown.length >= 2 && lines.slice(a, b).every(l => place(grown, l.cells))) { out.push({ from: a, to: b, cols: grown }); done = i = b; continue; }
      out.push({ from: i, to: j, cols }); done = i = j; continue;   // as it was found
    }
    i = j;
  }
  return out;
}

// ---------------------------------------------------------------- XML and ZIP
const xesc = s => String(s).replace(/[\u0000-\u0008\u000B\u000C\u000E-\u001F￾￿]/g, '').replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' })[c]);
let CRC;
function crc32(u8) {
  if (!CRC) { CRC = new Uint32Array(256); for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320 ^ (c >>> 1) : c >>> 1; CRC[n] = c >>> 0; } }
  let c = 0xFFFFFFFF; for (let i = 0; i < u8.length; i++) c = CRC[(c ^ u8[i]) & 255] ^ (c >>> 8); return (c ^ 0xFFFFFFFF) >>> 0;
}
async function zip(files, type) {             // files: [[name, text]] -> Blob
  const parts = [], cd = [];
  let off = 0;
  const now = new Date(), time = now.getHours() << 11 | now.getMinutes() << 5 | now.getSeconds() >> 1, date = (now.getFullYear() - 1980) << 9 | (now.getMonth() + 1) << 5 | now.getDate();
  for (const [name, text] of files) {
    const raw = new TextEncoder().encode(text), nb = new TextEncoder().encode(name), crc = crc32(raw);
    const data = new Uint8Array(await new Response(new Blob([raw]).stream().pipeThrough(new CompressionStream('deflate-raw'))).arrayBuffer());
    const h = new DataView(new ArrayBuffer(30)), c = new DataView(new ArrayBuffer(46));
    h.setUint32(0, 0x04034b50, true); h.setUint16(4, 20, true); h.setUint16(6, 0x0800, true); h.setUint16(8, 8, true); h.setUint16(10, time, true); h.setUint16(12, date, true);
    h.setUint32(14, crc, true); h.setUint32(18, data.length, true); h.setUint32(22, raw.length, true); h.setUint16(26, nb.length, true);
    c.setUint32(0, 0x02014b50, true); c.setUint16(4, 20, true); c.setUint16(6, 20, true); c.setUint16(8, 0x0800, true); c.setUint16(10, 8, true); c.setUint16(12, time, true); c.setUint16(14, date, true);
    c.setUint32(16, crc, true); c.setUint32(20, data.length, true); c.setUint32(24, raw.length, true); c.setUint16(28, nb.length, true); c.setUint32(42, off, true);
    parts.push(new Uint8Array(h.buffer), nb, data); cd.push(new Uint8Array(c.buffer), nb);
    off += 30 + nb.length + data.length;
  }
  const len = cd.reduce((a, x) => a + x.length, 0), e = new DataView(new ArrayBuffer(22));
  e.setUint32(0, 0x06054b50, true); e.setUint16(8, files.length, true); e.setUint16(10, files.length, true); e.setUint32(12, len, true); e.setUint32(16, off, true);
  return new Blob([...parts, ...cd, new Uint8Array(e.buffer)], { type });
}

// ---------------------------------------------------------------- the pages, read
// A page with (almost) no text is a scan: opt.ocr(page, prog), if given, reads its picture and
// gives the words back as pieces (no bold or italic: the OCR can't tell), with the page's size as
// read (a page read turned has its sides swapped). scans: pages left empty; turned: { degrees:
// [pages] }; poor: pages the OCR read badly (crooked, sideways, blurred).
async function readAll(pdfjs, view, pages, opt, prog, stop) {
  const out = [], scans = [], read = [], poor = [], turned = {};
  for (let k = 0; k < pages.length; k++) {
    stop();
    const at = k / pages.length * 0.85, part = 0.85 / pages.length;
    prog(at, `reading page ${pages[k]} of ${view.numPages}`);
    const page = await view.getPage(pages[k]);
    let p = await readPage(pdfjs, page);
    if (p.chars < 20 && opt.ocr) {
      const o = await opt.ocr(page, (f, t) => prog(at + part * f, `page ${pages[k]}: ${t}`));
      const chars = o.items.reduce((a, i) => a + i.t.length, 0);
      if (chars > p.chars) {
        p = layout(o.items, o.w || p.w, o.h || p.h, chars, p.pics); p.ocr = true; read.push(pages[k]);
        if (o.turned) (turned[o.turned] ||= []).push(pages[k]);
      }
      if (o.poor) poor.push(pages[k]);
    }
    if (p.chars < 20) scans.push(pages[k]);
    out.push(p);
    page.cleanup();
  }
  return { pages: out, scans, read, poor, turned };
}
function median(a) { if (!a.length) return 11; const s = [...a].sort((x, y) => x - y); return s[s.length >> 1]; }

// ---------------------------------------------------------------- Word
const CT_DOCX = `<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/><Override PartName="/word/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"/></Types>`;
const RELS = t => `<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="${t}"/></Relationships>`;
const DOC_RELS = `<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/></Relationships>`;
const STYLES = body => `<?xml version="1.0" encoding="UTF-8" standalone="yes"?><w:styles xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">
<w:docDefaults><w:rPrDefault><w:rPr><w:rFonts w:ascii="Calibri" w:hAnsi="Calibri" w:eastAsia="Calibri" w:cs="Calibri"/><w:sz w:val="${body}"/><w:szCs w:val="${body}"/><w:lang w:val="en-US"/></w:rPr></w:rPrDefault><w:pPrDefault><w:pPr><w:spacing w:after="120" w:line="264" w:lineRule="auto"/></w:pPr></w:pPrDefault></w:docDefaults>
<w:style w:type="paragraph" w:default="1" w:styleId="Normal"><w:name w:val="Normal"/><w:qFormat/></w:style>
<w:style w:type="paragraph" w:styleId="Heading1"><w:name w:val="heading 1"/><w:basedOn w:val="Normal"/><w:next w:val="Normal"/><w:qFormat/><w:pPr><w:keepNext/><w:spacing w:before="240" w:after="120"/><w:outlineLvl w:val="0"/></w:pPr><w:rPr><w:b/><w:sz w:val="${Math.round(body * 1.8)}"/></w:rPr></w:style>
<w:style w:type="paragraph" w:styleId="Heading2"><w:name w:val="heading 2"/><w:basedOn w:val="Normal"/><w:next w:val="Normal"/><w:qFormat/><w:pPr><w:keepNext/><w:spacing w:before="200" w:after="80"/><w:outlineLvl w:val="1"/></w:pPr><w:rPr><w:b/><w:sz w:val="${Math.round(body * 1.35)}"/></w:rPr></w:style>
<w:style w:type="table" w:styleId="Grid"><w:name w:val="Table Grid"/><w:tblPr><w:tblBorders><w:top w:val="single" w:sz="4" w:color="999999"/><w:left w:val="single" w:sz="4" w:color="999999"/><w:bottom w:val="single" w:sz="4" w:color="999999"/><w:right w:val="single" w:sz="4" w:color="999999"/><w:insideH w:val="single" w:sz="4" w:color="999999"/><w:insideV w:val="single" w:sz="4" w:color="999999"/></w:tblBorders><w:tblCellMar><w:left w:w="80" w:type="dxa"/><w:right w:w="80" w:type="dxa"/></w:tblCellMar></w:tblPr></w:style>
</w:styles>`;
const BULLET = /^\s*([•·▪◦‣●○■□➢➤►\-–—*]|\(?\d{1,3}[.)]|\(?[a-z][.)])\s+/;

function run(r, body, heading) {
  const t = xesc(r.t);
  if (!t) return '';
  const p = [];
  if (r.b && !heading) p.push('<w:b/>');
  if (r.i) p.push('<w:i/>');
  const hs = Math.round(r.size * 2);
  if (!heading && Math.abs(hs - body) > 2) p.push(`<w:sz w:val="${hs}"/><w:szCs w:val="${hs}"/>`);
  return `<w:r>${p.length ? '<w:rPr>' + p.join('') + '</w:rPr>' : ''}<w:t xml:space="preserve">${t}</w:t></w:r>`;
}
function wordPage(pg, body, first, keepBreaks) {
  const out = [];
  const L = pg.lines;
  if (!L.length) return '';
  const left = Math.min(...L.map(l => l.x0)), right = median(L.map(l => l.x1).sort((a, b) => b - a).slice(0, Math.max(1, L.length >> 2)));
  const width = Math.max(1, right - left);
  let pageBreak = !first && keepBreaks;
  const brk = () => { if (pageBreak) { pageBreak = false; return '<w:r><w:br w:type="page"/></w:r>'; } return ''; };
  const tables = findTables(L);
  let ti = 0, para = null;
  const flush = () => {
    if (!para) return;
    const sz = para.size * 2, h = sz >= body * 1.6 ? 'Heading1' : sz >= body * 1.2 && para.text.length < 150 ? 'Heading2' : '';
    const pPr = [];
    if (h) pPr.push(`<w:pStyle w:val="${h}"/>`);
    if (para.center) pPr.push('<w:jc w:val="center"/>');
    else if (para.indent > 4) pPr.push(`<w:ind w:left="${Math.round(para.indent * 20)}"/>`);
    if (para.before) pPr.push('<w:spacing w:before="200"/>');
    out.push(`<w:p>${pPr.length ? '<w:pPr>' + pPr.join('') + '</w:pPr>' : ''}${brk()}${para.runs.map(r => run(r, body, !!h)).join('')}</w:p>`);
    para = null;
  };
  for (let i = 0; i < L.length; i++) {
    if (ti < tables.length && tables[ti].from === i) {   // a table
      flush();
      const t = tables[ti++], cols = t.cols, tw = cols.map(([a, b], k) => Math.max(500, Math.round(((k + 1 < cols.length ? cols[k + 1][0] : b) - a) * 20) + 240));   // + the cells' margins
      if (pageBreak) out.push(`<w:p>${brk()}</w:p>`);
      let x = `<w:tbl><w:tblPr><w:tblStyle w:val="Grid"/><w:tblW w:w="0" w:type="auto"/><w:tblLayout w:type="fixed"/></w:tblPr><w:tblGrid>${tw.map(w => `<w:gridCol w:w="${w}"/>`).join('')}</w:tblGrid>`;
      for (const r of L.slice(t.from, t.to)) {
        x += '<w:tr>' + rowCells(cols, r).map((c, k) => `<w:tc><w:tcPr><w:tcW w:w="${tw[k]}" w:type="dxa"/></w:tcPr><w:p><w:pPr><w:spacing w:after="0"/></w:pPr>${c ? run({ t: c.t, b: c.b, i: false, size: r.size }, body, false) : ''}</w:p></w:tc>`).join('') + '</w:tr>';
      }
      out.push(x + '</w:tbl><w:p/>');
      i = t.to - 1;
      continue;
    }
    const l = L[i], prev = i ? L[i - 1] : null;
    const gap = prev ? l.y - prev.y : 0;
    const joins = para && prev && Math.abs(l.size - para.size) < para.size * 0.15 && gap > 0 && gap < l.size * 1.75 &&
      prev.x1 >= right - width * 0.18 && Math.abs(l.x0 - para.x0) < l.size * 2.5 && !BULLET.test(l.text) && !para.center;
    if (joins) {
      const last = para.runs[para.runs.length - 1];
      if (/[A-Za-zÀ-ÿ]-$/.test(last.t) && /^[a-zà-ÿ]/.test(l.text)) last.t = last.t.slice(0, -1);   // a word cut at the line's end
      else if (!/\s$/.test(last.t)) last.t += ' ';
      for (const r of l.runs) { const z = para.runs[para.runs.length - 1]; if (z.b === r.b && z.i === r.i && Math.abs(z.size - r.size) < 0.5) z.t += r.t; else para.runs.push({ ...r }); }
      para.text += ' ' + l.text;
      continue;
    }
    flush();
    const mid = (l.x0 + l.x1) / 2;
    para = { runs: l.runs.map(r => ({ ...r })), size: l.size, x0: l.x0, text: l.text,
      center: Math.abs(mid - (left + right) / 2) < width * 0.04 && l.x0 > left + width * 0.12,
      indent: l.x0 - left, before: prev && gap > l.size * 2.2 };
  }
  flush();
  if (pageBreak) out.push(`<w:p>${brk()}</w:p>`);
  return out.join('');
}
export async function toDocx(pdfjs, view, pages, opt, prog, stop) {
  const { pages: P, scans, read, poor, turned } = await readAll(pdfjs, view, pages, opt, prog, stop);
  prog(0.9, 'writing the Word file');
  const sizes = []; for (const p of P) for (const l of p.lines) for (const r of l.runs) for (let k = 0; k < Math.min(50, r.t.length); k++) sizes.push(r.size);
  const body = Math.max(14, Math.min(28, Math.round(median(sizes) * 2)));   // half-points
  const w = P[0] ? P[0].w : 595, h = P[0] ? P[0].h : 842;
  let xml = '';
  P.forEach((p, k) => { xml += wordPage(p, body, k === 0, opt.breaks !== false); });
  if (!xml) xml = '<w:p/>';
  const doc = `<?xml version="1.0" encoding="UTF-8" standalone="yes"?><w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body>${xml}<w:sectPr><w:pgSz w:w="${Math.round(w * 20)}" w:h="${Math.round(h * 20)}"${w > h ? ' w:orient="landscape"' : ''}/><w:pgMar w:top="1134" w:right="1134" w:bottom="1134" w:left="1134" w:header="567" w:footer="567" w:gutter="0"/></w:sectPr></w:body></w:document>`;
  const blob = await zip([['[Content_Types].xml', CT_DOCX], ['_rels/.rels', RELS('word/document.xml')], ['word/document.xml', doc], ['word/_rels/document.xml.rels', DOC_RELS], ['word/styles.xml', STYLES(body)]],
    'application/vnd.openxmlformats-officedocument.wordprocessingml.document');
  return { blob, scans, read, poor, turned, chars: P.reduce((a, p) => a + p.chars, 0) };
}

// ---------------------------------------------------------------- Excel
// "1.234,56" / "1,234.56" / "12%" / "(45)" / "€ 10" -> a number, or null (stays text)
function number(s, dec = '.') {
  let t = s.trim(), neg = false, pct = false;
  if (/^\(.*\)$/.test(t)) { neg = true; t = t.slice(1, -1); }
  t = t.replace(/[€$£¥\s ]|EUR|USD/g, '');
  if (t.endsWith('%')) { pct = true; t = t.slice(0, -1); }
  if (/^[-+]/.test(t)) { neg = neg !== (t[0] === '-'); t = t.slice(1); }
  if (t.endsWith('-')) { neg = !neg; t = t.slice(0, -1); }
  if (!/^\d[\d.,']*$/.test(t) || /[.,']$/.test(t)) return null;
  const dots = (t.match(/\./g) || []).length, commas = (t.match(/,/g) || []).length;
  t = t.replace(/'/g, '');
  if (dots && commas) t = t.lastIndexOf(',') > t.lastIndexOf('.') ? t.replace(/\./g, '').replace(',', '.') : t.replace(/,/g, '');
  else if (commas) t = commas === 1 && (dec === ',' || !/^\d{1,3},\d{3}$/.test(t)) ? t.replace(',', '.') : (/^\d{1,3}(,\d{3})+$/.test(t) ? t.replace(/,/g, '') : null);
  else if (dots > 1 || (dec === ',' && /^\d{1,3}\.\d{3}$/.test(t))) t = /^\d{1,3}(\.\d{3})+$/.test(t) ? t.replace(/\./g, '') : null;
  if (t == null || /^0\d/.test(t)) return null;              // 0123: a code, not a number
  let v = parseFloat(t);
  if (!isFinite(v)) return null;
  if (neg) v = -v;
  return { v: pct ? v / 100 : v, pct };
}
const colName = n => { let s = ''; n++; while (n) { const m = (n - 1) % 26; s = String.fromCharCode(65 + m) + s; n = (n - 1) / 26 | 0; } return s; };
function sheetXml(rows, dec) {               // rows: [[{t, b} | null]]; dec: the document's decimal mark
  const width = [];
  let x = '';
  rows.forEach((r, i) => {
    if (!r) return;
    let cs = '';
    r.forEach((c, k) => {
      if (!c || !c.t) return;
      width[k] = Math.max(width[k] || 6, Math.min(60, c.t.length + 2));
      const ref = colName(k) + (i + 1), n = number(c.t, dec);
      if (n) cs += `<c r="${ref}"${n.pct ? ' s="2"' : c.b ? ' s="1"' : ''}><v>${n.v}</v></c>`;
      else cs += `<c r="${ref}" t="inlineStr"${c.b ? ' s="1"' : ''}><is><t xml:space="preserve">${xesc(c.t)}</t></is></c>`;
    });
    if (cs) x += `<row r="${i + 1}">${cs}</row>`;
  });
  const cols = width.length ? '<cols>' + width.map((w, k) => `<col min="${k + 1}" max="${k + 1}" width="${w || 8}" customWidth="1"/>`).join('') + '</cols>' : '';
  return `<?xml version="1.0" encoding="UTF-8" standalone="yes"?><worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">${cols}<sheetData>${x}</sheetData></worksheet>`;
}
function pageRows(p) {                       // tables in their columns (from A), other lines whole in A
  const rows = [], T = findTables(p.lines);
  let ti = 0;
  for (let i = 0; i < p.lines.length; i++) {
    if (ti < T.length && T[ti].from === i) { const t = T[ti++]; for (let k = t.from; k < t.to; k++) rows.push(rowCells(t.cols, p.lines[k])); i = t.to - 1; continue; }
    rows.push([{ t: p.lines[i].text.trim(), b: p.lines[i].bold }]);
  }
  return rows;
}
// "0,50" or "0.50": which mark the document uses for decimals
function decimalMark(P) {
  let c = 0, d = 0;
  for (const p of P) for (const l of p.lines) for (const x of l.cells) { if (/\d,\d{1,2}(?!\d)/.test(x.t)) c++; if (/\d\.\d{1,2}(?!\d)/.test(x.t)) d++; }
  return c > d ? ',' : '.';
}
export async function toXlsx(pdfjs, view, pages, opt, prog, stop) {
  const { pages: P, scans, read, poor, turned } = await readAll(pdfjs, view, pages, opt, prog, stop);
  prog(0.9, 'writing the Excel file');
  const dec = decimalMark(P);
  const sheets = [];
  if (opt.perPage) P.forEach((p, k) => sheets.push(['Page ' + pages[k], pageRows(p)]));
  else { const all = []; P.forEach((p, k) => { if (k) all.push(null); all.push(...pageRows(p)); }); sheets.push(['PDF', all]); }
  const files = [
    ['[Content_Types].xml', `<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/><Override PartName="/xl/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"/>${sheets.map((s, k) => `<Override PartName="/xl/worksheets/sheet${k + 1}.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>`).join('')}</Types>`],
    ['_rels/.rels', RELS('xl/workbook.xml')],
    ['xl/workbook.xml', `<?xml version="1.0" encoding="UTF-8" standalone="yes"?><workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"><sheets>${sheets.map((s, k) => `<sheet name="${xesc(s[0])}" sheetId="${k + 1}" r:id="rId${k + 1}"/>`).join('')}</sheets></workbook>`],
    ['xl/_rels/workbook.xml.rels', `<?xml version="1.0" encoding="UTF-8" standalone="yes"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">${sheets.map((s, k) => `<Relationship Id="rId${k + 1}" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet${k + 1}.xml"/>`).join('')}<Relationship Id="rId${sheets.length + 1}" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/></Relationships>`],
    ['xl/styles.xml', `<?xml version="1.0" encoding="UTF-8" standalone="yes"?><styleSheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><fonts count="2"><font><sz val="11"/><name val="Calibri"/></font><font><b/><sz val="11"/><name val="Calibri"/></font></fonts><fills count="2"><fill><patternFill patternType="none"/></fill><fill><patternFill patternType="gray125"/></fill></fills><borders count="1"><border><left/><right/><top/><bottom/><diagonal/></border></borders><cellStyleXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0"/></cellStyleXfs><cellXfs count="3"><xf numFmtId="0" fontId="0" fillId="0" borderId="0" xfId="0"/><xf numFmtId="0" fontId="1" fillId="0" borderId="0" xfId="0" applyFont="1"/><xf numFmtId="10" fontId="0" fillId="0" borderId="0" xfId="0" applyNumberFormat="1"/></cellXfs></styleSheet>`],
    ...sheets.map((s, k) => [`xl/worksheets/sheet${k + 1}.xml`, sheetXml(s[1], dec)])
  ];
  const blob = await zip(files, 'application/vnd.openxmlformats-officedocument.spreadsheetml.sheet');
  return { blob, scans, read, poor, turned, chars: P.reduce((a, p) => a + p.chars, 0) };
}
export const _test = { number, findTables, columns, layout };
