// QR-gen: the QR code encoder, run by the phone or computer that opens the page.
// ISO/IEC 18004 Model 2: byte mode (UTF-8), versions 1-40, error correction L/M/Q/H,
// the 8 masks (the one with the lowest penalty is kept).
//   const q = QR.make(text, 'M')   ->  { size, ecl, version, mask, dark(x, y) }  (throws if too long)
// Copyright 2026 Zapirio. Licensed under the Apache License, Version 2.0.
(function () {
  'use strict';
  const LV = { L: 0, M: 1, Q: 2, H: 3 };
  const FMT_BITS = [1, 0, 3, 2];                     // the level as written in the format bits
  // per level (L, M, Q, H) and version: error correction codewords per block, and blocks
  const ECC = [
    [-1, 7, 10, 15, 20, 26, 18, 20, 24, 30, 18, 20, 24, 26, 30, 22, 24, 28, 30, 28, 28, 28, 28, 30, 30, 26, 28, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30],
    [-1, 10, 16, 26, 18, 24, 16, 18, 22, 22, 26, 30, 22, 22, 24, 24, 28, 28, 26, 26, 26, 26, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28],
    [-1, 13, 22, 18, 26, 18, 24, 18, 22, 20, 24, 28, 26, 24, 20, 30, 24, 28, 28, 26, 30, 28, 30, 30, 30, 30, 28, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30],
    [-1, 17, 28, 22, 16, 22, 28, 26, 26, 24, 28, 24, 28, 22, 24, 24, 30, 28, 28, 26, 28, 30, 24, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30]];
  const BLOCKS = [
    [-1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 4, 4, 4, 4, 4, 6, 6, 6, 6, 7, 8, 8, 9, 9, 10, 12, 12, 12, 13, 14, 15, 16, 17, 18, 19, 19, 20, 21, 22, 24, 25],
    [-1, 1, 1, 1, 2, 2, 4, 4, 4, 5, 5, 5, 8, 9, 9, 10, 10, 11, 13, 14, 16, 17, 17, 18, 20, 21, 23, 25, 26, 28, 29, 31, 33, 35, 37, 38, 40, 43, 45, 47, 49],
    [-1, 1, 1, 2, 2, 4, 4, 6, 6, 8, 8, 8, 10, 12, 16, 12, 17, 16, 18, 21, 20, 23, 23, 25, 27, 29, 34, 34, 35, 38, 40, 43, 45, 48, 51, 53, 56, 59, 62, 65, 68],
    [-1, 1, 1, 2, 4, 4, 4, 5, 6, 8, 8, 11, 11, 16, 16, 18, 16, 19, 21, 25, 25, 25, 34, 30, 32, 35, 37, 40, 42, 45, 48, 51, 54, 57, 60, 63, 66, 70, 74, 77, 81]];

  // modules that carry data (all minus the function patterns), in bits
  function rawModules(v) {
    let r = (16 * v + 128) * v + 64;
    if (v >= 2) { const n = Math.floor(v / 7) + 2; r -= (25 * n - 10) * n - 55; if (v >= 7) r -= 36; }
    return r;
  }
  const dataCodewords = (v, e) => Math.floor(rawModules(v) / 8) - ECC[e][v] * BLOCKS[e][v];

  // ---- Reed-Solomon over GF(256), polynomial 0x11D
  function gmul(x, y) {
    let z = 0;
    for (let i = 7; i >= 0; i--) { z = (z << 1) ^ ((z >>> 7) * 0x11D); z ^= ((y >>> i) & 1) * x; }
    return z & 255;
  }
  function rsDivisor(deg) {
    const r = new Array(deg).fill(0); r[deg - 1] = 1;
    let root = 1;
    for (let i = 0; i < deg; i++) {
      for (let j = 0; j < deg; j++) { r[j] = gmul(r[j], root); if (j + 1 < deg) r[j] ^= r[j + 1]; }
      root = gmul(root, 2);
    }
    return r;
  }
  function rsRemainder(data, div) {
    const r = div.map(() => 0);
    for (const b of data) {
      const f = b ^ r.shift(); r.push(0);
      div.forEach((c, i) => r[i] ^= gmul(c, f));
    }
    return r;
  }

  function alignPos(v, size) {
    if (v == 1) return [];
    const n = Math.floor(v / 7) + 2, step = v == 32 ? 26 : Math.ceil((v * 4 + 4) / (n * 2 - 2)) * 2;
    const r = [6];
    for (let p = size - 7; r.length < n; p -= step) r.splice(1, 0, p);
    return r;
  }

  function make(text, level) {
    const e = LV[level] ?? 1;
    const bytes = Array.from(new TextEncoder().encode(String(text)));
    let v = 1;
    for (; v <= 40; v++) if (4 + (v < 10 ? 8 : 16) + bytes.length * 8 <= dataCodewords(v, e) * 8) break;
    if (v > 40) throw new Error('too long for a QR code');
    // the bits: mode 0100 (bytes), the count, the data, terminator, padding
    const bits = [];
    const put = (val, n) => { for (let i = n - 1; i >= 0; i--) bits.push((val >>> i) & 1); };
    put(4, 4); put(bytes.length, v < 10 ? 8 : 16); bytes.forEach(b => put(b, 8));
    const cap = dataCodewords(v, e) * 8;
    put(0, Math.min(4, cap - bits.length));
    put(0, (8 - bits.length % 8) % 8);
    for (let p = 0xEC; bits.length < cap; p ^= 0xEC ^ 0x11) put(p, 8);
    const data = [];
    for (let i = 0; i < bits.length; i += 8) data.push(bits.slice(i, i + 8).reduce((a, b) => a * 2 + b, 0));
    // split in blocks, add the error correction, interleave
    const nb = BLOCKS[e][v], ec = ECC[e][v], raw = Math.floor(rawModules(v) / 8);
    const nShort = nb - raw % nb, shortLen = Math.floor(raw / nb);
    const div = rsDivisor(ec), blocks = [];
    for (let i = 0, k = 0; i < nb; i++) {
      const dl = shortLen - ec + (i < nShort ? 0 : 1);
      const d = data.slice(k, k + dl); k += dl;
      const b = d.concat(rsRemainder(d, div));
      if (i < nShort) b.splice(dl, 0, -1);          // short blocks: a hole to keep columns aligned
      blocks.push(b);
    }
    const words = [];
    for (let i = 0; i < blocks[0].length; i++) blocks.forEach(b => { if (b[i] != -1) words.push(b[i]); });

    // the matrix
    const size = v * 4 + 17;
    const M = [], F = [];                             // modules, and "function pattern" marks
    for (let y = 0; y < size; y++) { M.push(new Uint8Array(size)); F.push(new Uint8Array(size)); }
    const set = (x, y, d) => { M[y][x] = d ? 1 : 0; F[y][x] = 1; };
    for (let i = 0; i < size; i++) { set(6, i, i % 2 == 0); set(i, 6, i % 2 == 0); }   // timing
    const finder = (cx, cy) => {
      for (let dy = -4; dy <= 4; dy++) for (let dx = -4; dx <= 4; dx++) {
        const x = cx + dx, y = cy + dy, d = Math.max(Math.abs(dx), Math.abs(dy));
        if (x >= 0 && x < size && y >= 0 && y < size) set(x, y, d != 2 && d != 4);
      }
    };
    finder(3, 3); finder(size - 4, 3); finder(3, size - 4);
    const ap = alignPos(v, size);
    ap.forEach((ax, i) => ap.forEach((ay, j) => {
      if ((i == 0 && j == 0) || (i == 0 && j == ap.length - 1) || (i == ap.length - 1 && j == 0)) return;
      for (let dy = -2; dy <= 2; dy++) for (let dx = -2; dx <= 2; dx++) set(ax + dx, ay + dy, Math.max(Math.abs(dx), Math.abs(dy)) != 1);
    }));
    const format = mask => {                          // the 15 format bits, both copies
      const d = FMT_BITS[e] << 3 | mask;
      let r = d;
      for (let i = 0; i < 10; i++) r = (r << 1) ^ ((r >>> 9) * 0x537);
      const b = (d << 10 | r) ^ 0x5412, bit = i => (b >>> i) & 1;
      for (let i = 0; i <= 5; i++) set(8, i, bit(i));
      set(8, 7, bit(6)); set(8, 8, bit(7)); set(7, 8, bit(8));
      for (let i = 9; i < 15; i++) set(14 - i, 8, bit(i));
      for (let i = 0; i < 8; i++) set(size - 1 - i, 8, bit(i));
      for (let i = 8; i < 15; i++) set(8, size - 15 + i, bit(i));
      set(8, size - 8, 1);                            // the dark module
    };
    format(0);                                        // reserves the places
    if (v >= 7) {                                     // version bits
      let r = v;
      for (let i = 0; i < 12; i++) r = (r << 1) ^ ((r >>> 11) * 0x1F25);
      const b = v << 12 | r;
      for (let i = 0; i < 18; i++) {
        const d = (b >>> i) & 1, a = size - 11 + i % 3, c = Math.floor(i / 3);
        set(a, c, d); set(c, a, d);
      }
    }
    // the codewords, in the zigzag
    let i = 0;
    for (let right = size - 1; right >= 1; right -= 2) {
      if (right == 6) right = 5;
      for (let vert = 0; vert < size; vert++) for (let j = 0; j < 2; j++) {
        const x = right - j, up = ((right + 1) & 2) == 0, y = up ? size - 1 - vert : vert;
        if (!F[y][x] && i < words.length * 8) { M[y][x] = (words[i >>> 3] >>> (7 - (i & 7))) & 1; i++; }
      }
    }
    const MASKS = [(x, y) => (x + y) % 2 == 0, (x, y) => y % 2 == 0, (x, y) => x % 3 == 0, (x, y) => (x + y) % 3 == 0,
      (x, y) => (Math.floor(x / 3) + Math.floor(y / 2)) % 2 == 0, (x, y) => x * y % 2 + x * y % 3 == 0,
      (x, y) => (x * y % 2 + x * y % 3) % 2 == 0, (x, y) => ((x + y) % 2 + x * y % 3) % 2 == 0];
    const applyMask = m => { for (let y = 0; y < size; y++) for (let x = 0; x < size; x++) if (!F[y][x] && MASKS[m](x, y)) M[y][x] ^= 1; };
    let best = 0, bestP = Infinity;
    for (let m = 0; m < 8; m++) {
      applyMask(m); format(m);
      const p = penalty(M, size);
      if (p < bestP) { bestP = p; best = m; }
      applyMask(m);                                   // undo (XOR)
    }
    applyMask(best); format(best);
    return { size, version: v, ecl: level, mask: best, dark: (x, y) => M[y][x] == 1, rows: M };
  }

  function penalty(M, n) {
    let p = 0;
    const lines = [];
    for (let y = 0; y < n; y++) lines.push(Array.from(M[y]));
    for (let x = 0; x < n; x++) { const c = []; for (let y = 0; y < n; y++) c.push(M[y][x]); lines.push(c); }
    for (const l of lines) {
      for (let i = 0, run = 1; i < n; i++) {           // runs of 5+
        if (i + 1 < n && l[i + 1] == l[i]) run++;
        else { if (run >= 5) p += run - 2; run = 1; }
      }
      const s = '0000' + l.join('') + '0000';         // finder-like, with 4 light modules on a side (the border is light)
      for (const f of ['10111010000', '00001011101'])
        for (let k = s.indexOf(f); k >= 0; k = s.indexOf(f, k + 1)) p += 40;
    }
    for (let y = 0; y + 1 < n; y++) for (let x = 0; x + 1 < n; x++) {   // 2x2 blocks
      const c = M[y][x];
      if (c == M[y][x + 1] && c == M[y + 1][x] && c == M[y + 1][x + 1]) p += 3;
    }
    let dark = 0;
    for (let y = 0; y < n; y++) for (let x = 0; x < n; x++) dark += M[y][x];
    p += (Math.ceil(Math.abs(dark * 20 - n * n * 10) / (n * n)) - 1) * 10;
    return p;
  }

  (typeof window != 'undefined' ? window : globalThis).QR = { make };
})();
