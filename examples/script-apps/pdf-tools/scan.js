// PDF Tools, the scanner: finds the sheet of paper in a photo, takes it out straight, and
// cleans it (shadows, grey paper). Plain arithmetic on the pixels, no library. It runs with
// pdfenc.js, in its Worker when the browser allows it, never on the board.
// Copyright 2026 Zapirio. Licensed under the Apache License, Version 2.0.

// ---------- the paper's corners ----------
// Its four sides are straight and long, with the paper on the bright side (or on the dark one:
// a coloured sheet on a white table). Each edge pixel votes for the line it lies on (Hough),
// by the direction in which the picture gets brighter: so left, right, top and bottom sides
// are four separate groups. The best lines of each group are tried together, and the four
// that have an edge all along, and enclose the most, win.
// j = { px: RGBA, w, h } (small: 400 pixels are plenty) -> { quad: [[x, y] * 4] from 0 to 1,
// clockwise from the top left, sure }; quad null: nothing that looks like a sheet
export async function findPaper(j) {
  const { w, h } = j, px = new Uint8ClampedArray(j.px), n = w * h;
  let I = new Float32Array(n);
  for (let i = 0, o = 0; i < n; i++, o += 4) I[i] = 0.3 * px[o] + 0.59 * px[o + 1] + 0.11 * px[o + 2];
  I = blur(blur(I, w, h, 1), w, h, 1);
  const gx = new Float32Array(n), gy = new Float32Array(n), gm = new Float32Array(n);
  for (let y = 1; y < h - 1; y++) for (let x = 1; x < w - 1; x++) {
    const i = y * w + x;
    gx[i] = (I[i + 1] - I[i - 1]) / 2 + (I[i + 1 - w] - I[i - 1 - w] + I[i + 1 + w] - I[i - 1 + w]) / 4;
    gy[i] = (I[i + w] - I[i - w]) / 2 + (I[i + w - 1] - I[i - w - 1] + I[i + w + 1] - I[i - w + 1]) / 4;
    gm[i] = Math.hypot(gx[i], gy[i]);
  }
  const sorted = Float32Array.from(gm).sort(), thr = Math.max(3, Math.min(14, sorted[Math.floor(n * 0.8)]));
  // the votes: 180 directions of 2 degrees, distance from the middle of the picture
  const T = 180, R = Math.ceil(Math.hypot(w, h) / 2) + 2, RN = 2 * R + 1, acc = new Float32Array(T * RN);
  const cs = [], sn = []; for (let t = 0; t < T; t++) { cs.push(Math.cos(t * Math.PI / 90)); sn.push(Math.sin(t * Math.PI / 90)); }
  const cx = (w - 1) / 2, cy = (h - 1) / 2;
  for (let y = 2; y < h - 2; y++) for (let x = 2; x < w - 2; x++) {
    const i = y * w + x, m = gm[i]; if (m < thr) continue;
    const ux = gx[i] / m, uy = gy[i] / m, dx = Math.round(ux), dy = Math.round(uy);
    if (m < gm[i + dx + dy * w] || m <= gm[i - dx - dy * w]) continue;      // only the crest of the edge
    const t0 = Math.round(Math.atan2(uy, ux) * 90 / Math.PI), v = Math.min(m, 25);
    for (let k = -4; k <= 4; k++) {
      const t = (t0 + k + T) % T, r = (x - cx) * cs[t] + (y - cy) * sn[t] + R, r0 = Math.floor(r), f = r - r0;
      acc[t * RN + r0] += v * (1 - f); acc[t * RN + r0 + 1] += v * f;
    }
  }
  const best = { s: 0, L: null, q: null, sup: null };
  for (const pol of [1, -1]) {                  // the paper brighter than what is around, or darker
    // sides: left, top, right, bottom; the direction towards the inside of the sheet
    const sides = [0, 45, 90, 135].map((mid, k) => {
      const c = pol > 0 ? mid : (mid + 90) % T, L = peaks(acc, T, RN, c, 9);
      const o = L.map(p => ({ nx: pol * cs[p.t], ny: pol * sn[p.t], d: pol * (p.r - R) }));
      // the edge of the photo: the sheet may go out of it
      o.push([{ nx: 1, ny: 0, d: 1 - cx }, { nx: 0, ny: 1, d: 1 - cy }, { nx: -1, ny: 0, d: 1 - cx }, { nx: 0, ny: -1, d: 1 - cy }][k]);
      o[o.length - 1].rim = true;
      return o;
    });
    for (const l of sides[0]) for (const r of sides[2]) {
      if (l.nx * r.nx + l.ny * r.ny > -0.75) continue;
      for (const t of sides[1]) for (const b of sides[3]) {
        if (t.nx * b.nx + t.ny * b.ny > -0.75) continue;
        const rims = !!l.rim + !!r.rim + !!t.rim + !!b.rim; if (rims > 2) continue;
        const q = [meet(l, t), meet(t, r), meet(r, b), meet(b, l)].map(p => p && [p[0] + cx, p[1] + cy]);
        if (q.some(p => !p || p[0] < -w * 0.04 || p[0] > w * 1.04 || p[1] < -h * 0.04 || p[1] > h * 1.04)) continue;
        const a = area(q) / n; if (a < 0.12 || !square(q)) continue;
        const wgt = 0.35 + 0.65 * Math.sqrt(a); if (wgt <= best.s) continue;
        const L = [t, r, b, l]; let sum = 0, low = 1; const sup = [];
        for (let k = 0; k < 4; k++) {
          const s = L[k].rim ? 0.5 : support(q[k], q[(k + 1) % 4], L[k], pol);
          sup.push(s); sum += s; low = Math.min(low, s); if (s < 0.35) break;
        }
        if (low < 0.35) continue;
        const s = wgt * (sum / 4) * (0.6 + 0.4 * low);
        if (s > best.s) Object.assign(best, { s, L, q, sup, pol });
      }
    }
  }
  if (!best.q) return { quad: null, sure: false };
  // each side again, to a fraction of a pixel: the crest of the edge at many points, a line through them
  const L = best.L.map((l, k) => l.rim ? l : refine(best.q[k], best.q[(k + 1) % 4], l, best.pol));
  let q = [meet(L[3], L[0]), meet(L[0], L[1]), meet(L[1], L[2]), meet(L[2], L[3])];
  q = q.every(p => p) ? q.map(p => [p[0] + cx, p[1] + cy]) : best.q;
  if (!square(q)) q = best.q;
  const mx = (q[0][0] + q[1][0] + q[2][0] + q[3][0]) / 4, my = (q[0][1] + q[1][1] + q[2][1] + q[3][1]) / 4;
  const quad = q.map(([x, y]) => [x + (mx - x) * 0.008, y + (my - y) * 0.008])          // a hair inside: no line of table around the page
    .map(([x, y]) => [Math.min(1, Math.max(0, (x + 0.5) / w)), Math.min(1, Math.max(0, (y + 0.5) / h))]);
  return { quad, sure: best.sup.every((s, k) => best.L[k].rim || s > 0.6) && best.sup.reduce((a, b) => a + b) / 4 > 0.68 };

  function at(A, x, y) { x = Math.round(x); y = Math.round(y); return x < 0 || y < 0 || x >= w || y >= h ? NaN : A[y * w + x]; }
  function support(a, b, l, pol) {              // how much of the side has an edge, with the paper on its inner side
    const N = 36; let hit = 0, seen = 0;
    for (let k = 1; k < N; k++) {
      const x = a[0] + (b[0] - a[0]) * k / N, y = a[1] + (b[1] - a[1]) * k / N;
      const i = at(I, x + l.nx * 5, y + l.ny * 5), o = at(I, x - l.nx * 5, y - l.ny * 5);
      if (isNaN(i) || isNaN(o)) continue;
      seen++; if ((i - o) * pol < 4) continue;            // a line printed on the page: white on both sides
      for (let e = -2; e <= 2; e++) {
        const g = (at(gx, x + l.nx * e, y + l.ny * e) * l.nx + at(gy, x + l.nx * e, y + l.ny * e) * l.ny) * pol;
        if (g > thr * 0.6) { hit++; break; }
      }
    }
    if (seen < N / 3) return 0.4;
    return hit / seen;
  }
  function refine(a, b, l, pol) {
    let P = [];
    for (let k = 4; k <= 76; k++) {
      const x = a[0] + (b[0] - a[0]) * k / 80, y = a[1] + (b[1] - a[1]) * k / 80; let m = thr * 0.6, best = null;
      for (let e = -4; e <= 4; e += 0.5) {
        const X = x + l.nx * e, Y = y + l.ny * e, x0 = Math.floor(X), y0 = Math.floor(Y);
        if (x0 < 1 || y0 < 1 || x0 > w - 3 || y0 > h - 3) continue;
        const fx = X - x0, fy = Y - y0, i = y0 * w + x0, bl = A => (A[i] * (1 - fx) + A[i + 1] * fx) * (1 - fy) + (A[i + w] * (1 - fx) + A[i + w + 1] * fx) * fy;
        const g = (bl(gx) * l.nx + bl(gy) * l.ny) * pol; if (g > m) { m = g; best = [X - cx, Y - cy]; }
      }
      if (best) P.push(best);
    }
    let r = l;
    for (let pass = 0; pass < 3 && P.length > 12; pass++) {
      let sx = 0, sy = 0; for (const p of P) { sx += p[0]; sy += p[1]; } sx /= P.length; sy /= P.length;
      let xx = 0, xy = 0, yy = 0; for (const p of P) { const X = p[0] - sx, Y = p[1] - sy; xx += X * X; xy += X * Y; yy += Y * Y; }
      const th = Math.atan2(2 * xy, xx - yy) / 2; let nx = -Math.sin(th), ny = Math.cos(th); if (nx * l.nx + ny * l.ny < 0) { nx = -nx; ny = -ny; }
      if (nx * l.nx + ny * l.ny < 0.995) return l;
      r = { nx, ny, d: nx * sx + ny * sy };
      const D = P.map(p => Math.abs(p[0] * nx + p[1] * ny - r.d)), lim = Math.max(0.6, 2 * [...D].sort((p, q) => p - q)[D.length >> 1]);
      P = P.filter((p, i) => D[i] <= lim);
    }
    return r;
  }
}
function blur(a, w, h, r) {
  const t = new Float32Array(a.length), o = new Float32Array(a.length), n = 2 * r + 1, X = (v, m) => v < 0 ? 0 : v >= m ? m - 1 : v;
  for (let y = 0; y < h; y++) { let s = 0; for (let k = -r; k <= r; k++) s += a[y * w + X(k, w)]; for (let x = 0; x < w; x++) { t[y * w + x] = s / n; s += a[y * w + X(x + r + 1, w)] - a[y * w + X(x - r, w)]; } }
  for (let x = 0; x < w; x++) { let s = 0; for (let k = -r; k <= r; k++) s += t[X(k, h) * w + x]; for (let y = 0; y < h; y++) { o[y * w + x] = s / n; s += t[X(y + r + 1, h) * w + x] - t[X(y - r, h) * w + x]; } }
  return o;
}
function peaks(acc, T, RN, mid, max) {          // the lines with the most votes, within 46 degrees of a direction
  const c = [];
  for (let k = -23; k <= 23; k++) { const t = (mid + k + T) % T; for (let r = 1; r < RN - 1; r++) { const v = acc[t * RN + r]; if (v > 60 && v >= acc[t * RN + r - 1] && v > acc[t * RN + r + 1]) c.push({ t, r, v, k }); } }
  c.sort((a, b) => b.v - a.v);
  const o = [];
  for (const p of c) { if (o.length >= max) break; if (!o.some(q => Math.abs(q.k - p.k) < 5 && Math.abs(q.r - p.r) < 6)) o.push(p); }
  return o;
}
function meet(a, b) { const d = a.nx * b.ny - a.ny * b.nx; return Math.abs(d) < 0.2 ? null : [(a.d * b.ny - b.d * a.ny) / d, (a.nx * b.d - b.nx * a.d) / d]; }
function area(q) { let s = 0; for (let k = 0; k < 4; k++) { const a = q[k], b = q[(k + 1) % 4]; s += a[0] * b[1] - b[0] * a[1]; } return s / 2; }
function square(q) {                            // corners between 50 and 130 degrees, no side too short
  for (let k = 0; k < 4; k++) {
    const p = q[(k + 3) % 4], c = q[k], n = q[(k + 1) % 4], ax = n[0] - c[0], ay = n[1] - c[1], bx = p[0] - c[0], by = p[1] - c[1], la = Math.hypot(ax, ay), lb = Math.hypot(bx, by);
    if (la < 20 || lb < 20 || ax * by - ay * bx <= 0 || Math.abs(ax * bx + ay * by) / (la * lb) > 0.643) return false;
  }
  return true;
}

// ---------- the sheet, straight ----------
// The true width / height of a sheet seen at an angle: its corners tell how the camera looked
// at it (Zhang and He, "Whiteboard scanning"). Seen from right above, the sides are enough.
function shape(q, w, h) {
  const len = (a, b) => Math.hypot(a[0] - b[0], a[1] - b[1]);
  const W = Math.max(len(q[0], q[1]), len(q[3], q[2])), H = Math.max(len(q[0], q[3]), len(q[1], q[2]));
  let r = W / H;
  const [m1, m2, m4, m3] = q.map(p => [p[0] - w / 2, p[1] - h / 2, 1]);
  const X = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]], D = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
  const c = X(m1, m4), k2 = D(c, m3) / D(X(m2, m4), m3), k3 = D(c, m2) / D(X(m3, m4), m2);
  const n2 = m2.map((v, i) => k2 * v - m1[i]), n3 = m3.map((v, i) => k3 * v - m1[i]);
  const f2 = -(n2[0] * n3[0] + n2[1] * n3[1]) / (n2[2] * n3[2]), f = Math.sqrt(f2) / Math.max(w, h);
  if (f > 0.4 && f < 3) {
    const v = Math.sqrt(((n2[0] ** 2 + n2[1] ** 2) / f2 + n2[2] ** 2) / ((n3[0] ** 2 + n3[1] ** 2) / f2 + n3[2] ** 2));
    if (v > r * 0.45 && v < r * 2.2) r = v;
  }
  const l = Math.max(r, 1 / r), s = Math.abs(l / Math.SQRT2 - 1) < 0.045 ? Math.SQRT2 : Math.abs(l / (11 / 8.5) - 1) < 0.03 ? 11 / 8.5 : l;   // almost A4, almost Letter: exactly that
  return { r: r > 1 ? s : 1 / s, long: Math.max(W, H) };
}
// j = { px: RGBA, w, h, quad, rot: 0-3 quarter turns clockwise, max } -> { out: RGBA, w, h }
export async function cropPaper(j) {
  const { w, h } = j, S = new Uint8ClampedArray(j.px), q = j.quad.map(([x, y]) => [x * w, y * h]);
  const full = j.quad.every(([x, y], k) => x === (k === 1 || k === 2 ? 1 : 0) && y === (k > 1 ? 1 : 0));
  const s = full ? { r: w / h, long: Math.max(w, h) } : shape(q, w, h), long = Math.round(Math.min(j.max, s.long));
  const A = Math.max(1, s.r >= 1 ? long : Math.round(long * s.r)), B = Math.max(1, s.r >= 1 ? Math.round(long / s.r) : long);
  // the unit square onto the four corners
  const [[x0, y0], [x1, y1], [x2, y2], [x3, y3]] = q, dx1 = x1 - x2, dx2 = x3 - x2, dy1 = y1 - y2, dy2 = y3 - y2, sx = x0 - x1 + x2 - x3, sy = y0 - y1 + y2 - y3, d = dx1 * dy2 - dx2 * dy1;
  const g = (sx * dy2 - dx2 * sy) / d, hh = (dx1 * sy - sx * dy1) / d, a = x1 - x0 + g * x1, b = x3 - x0 + hh * x3, dd = y1 - y0 + g * y1, e = y3 - y0 + hh * y3;
  const rot = (j.rot || 0) & 3, OW = rot & 1 ? B : A, OH = rot & 1 ? A : B, out = new Uint8ClampedArray(OW * OH * 4);
  const sub = s.long / long > 1.3 ? 2 : 1, step = 1 / sub, W1 = w - 1.001, H1 = h - 1.001;   // made much smaller: 4 samples a pixel
  for (let y = 0; y < B; y++) for (let x = 0; x < A; x++) {
    let R = 0, G = 0, Bl = 0;
    for (let sy = 0; sy < sub; sy++) for (let sx = 0; sx < sub; sx++) {
      const u = (x + (sx + 0.5) * step) / A, v = (y + (sy + 0.5) * step) / B, z = g * u + hh * v + 1;
      let X = (a * u + b * v + x0) / z - 0.5, Y = (dd * u + e * v + y0) / z - 0.5;
      X = X < 0 ? 0 : X > W1 ? W1 : X; Y = Y < 0 ? 0 : Y > H1 ? H1 : Y;
      const ix = X | 0, iy = Y | 0, fx = X - ix, fy = Y - iy, p = (iy * w + ix) * 4, r = p + w * 4, wa = (1 - fx) * (1 - fy), wb = fx * (1 - fy), wc = (1 - fx) * fy, wd = fx * fy;
      R += S[p] * wa + S[p + 4] * wb + S[r] * wc + S[r + 4] * wd; G += S[p + 1] * wa + S[p + 5] * wb + S[r + 1] * wc + S[r + 5] * wd; Bl += S[p + 2] * wa + S[p + 6] * wb + S[r + 2] * wc + S[r + 6] * wd;
    }
    const X = rot === 0 ? x : rot === 1 ? B - 1 - y : rot === 2 ? A - 1 - x : y, Y = rot === 0 ? y : rot === 1 ? x : rot === 2 ? B - 1 - y : A - 1 - x, o = (Y * OW + X) * 4, k = 1 / (sub * sub);
    out[o] = R * k; out[o + 1] = G * k; out[o + 2] = Bl * k; out[o + 3] = 255;
  }
  return { out, w: OW, h: OH };
}

// ---------- clean ----------
// The light on the paper, looked at in small squares (the paper is the bright part of each one;
// a dark square, a picture or a heading, takes the light of the squares around), is divided out:
// shadows go, and the paper becomes white. Then the grey between ink and paper is stretched.
// j = { px: RGBA, w, h, look: 'auto' | 'color' | 'gray' | 'bw' | 'none', q } -> { out: a JPEG, w, h, gray }
export async function cleanPaper(j, encode) {
  const { w, h } = j, P = new Uint8ClampedArray(j.px), look = j.look;
  let gray = false;
  clean: if (look !== 'none') {
    const c = Math.max(8, Math.round(Math.max(w, h) / 90)), gw = Math.ceil(w / c), gh = Math.ceil(h / c), M = [0, 1, 2].map(() => new Float32Array(gw * gh)), Lm = new Float32Array(gw * gh);
    const hist = new Uint32Array(256);
    for (let y = 0; y < gh; y++) for (let x = 0; x < gw; x++) {
      hist.fill(0); let n = 0; const xe = Math.min(w, x * c + c), ye = Math.min(h, y * c + c);
      for (let v = y * c; v < ye; v++) for (let u = x * c; u < xe; u++) { const o = (v * w + u) * 4; hist[(P[o] * 77 + P[o + 1] * 150 + P[o + 2] * 29) >> 8]++; n++; }
      let t = 255, s = 0; while (t > 0 && (s += hist[t]) < n * 0.3) t--;                 // the brightest third is the paper
      let r = 0, g = 0, b = 0, m = 0;
      for (let v = y * c; v < ye; v++) for (let u = x * c; u < xe; u++) { const o = (v * w + u) * 4; if (((P[o] * 77 + P[o + 1] * 150 + P[o + 2] * 29) >> 8) >= t) { r += P[o]; g += P[o + 1]; b += P[o + 2]; m++; } }
      const i = y * gw + x; M[0][i] = r / m; M[1][i] = g / m; M[2][i] = b / m; Lm[i] = (M[0][i] * 77 + M[1][i] * 150 + M[2][i] * 29) / 256;
    }
    const top = Float32Array.from(Lm).sort()[Math.floor(Lm.length * 0.9)];
    // a square is paper if it is not much darker than the brightest around it (a shadow changes slowly, a
    // picture at once) and has the paper's own tint; the others are filled from the squares around
    const near = grow(Lm, gw, gh, 14), tint = [0, 1, 2].map(k => { const a = []; Lm.forEach((v, i) => { if (v >= top * 0.9) a.push(M[k][i] / v); }); return a.sort((p, q) => p - q)[a.length >> 1]; });
    const ok = Lm.map((v, i) => v > near[i] * 0.6 && v > top * 0.2 && [0, 1, 2].every(k => Math.abs(M[k][i] / v - tint[k]) < 0.16) ? 1 : 0);
    if (look === 'auto' && ok.reduce((a, b) => a + b, 0) < ok.length * 0.5) break clean;   // hardly any paper: a picture, left as it is
    const W0 = ok, F = M.map(m => m.map((v, i) => v * ok[i]));
    const w1 = blur(blur(W0, gw, gh, 1), gw, gh, 1), f1 = F.map(m => blur(blur(m, gw, gh, 1), gw, gh, 1)), w2 = blur(blur(W0, gw, gh, 9), gw, gh, 9), f2 = F.map(m => blur(blur(m, gw, gh, 9), gw, gh, 9));
    const bg = [0, 1, 2].map(k => w1.map((v, i) => { const t = Math.min(1, v * 2.5), a = v > 0.001 ? f1[k][i] / v : 0, b = w2[i] > 0.0001 ? f2[k][i] / w2[i] : top; return Math.max(24, a * t + b * (1 - t)); }));
    const lo = look === 'bw' ? 0.5 : 0.1, hi = look === 'bw' ? 0.8 : 0.9, lut = new Uint8ClampedArray(1101);
    for (let i = 0; i <= 1100; i++) { const t = Math.min(1, Math.max(0, (i / 1000 - lo) / (hi - lo))); lut[i] = 255 * (look === 'bw' ? t * t * (3 - 2 * t) : t); }
    let col = 0, seen = 0;
    for (let y = 0; y < h; y++) {
      const fy = Math.min(gh - 1, Math.max(0, (y + 0.5) / c - 0.5)), y0 = Math.min(gh - 1, fy | 0), y1 = Math.min(gh - 1, y0 + 1), ty = fy - y0;
      for (let x = 0; x < w; x++) {
        const fx = Math.min(gw - 1, Math.max(0, (x + 0.5) / c - 0.5)), x0 = fx | 0, x1 = Math.min(gw - 1, x0 + 1), tx = fx - x0, a = y0 * gw + x0, b = y0 * gw + x1, d = y1 * gw + x0, e = y1 * gw + x1, wa = (1 - tx) * (1 - ty), wb = tx * (1 - ty), wd = (1 - tx) * ty, we = tx * ty, o = (y * w + x) * 4;
        for (let k = 0; k < 3; k++) { const g = bg[k], v = P[o + k] / (g[a] * wa + g[b] * wb + g[d] * wd + g[e] * we); P[o + k] = v >= 1.1 ? 255 : lut[(v * 1000) | 0]; }
        if ((x + y * 7) % 13 === 0) { seen++; if (Math.max(P[o], P[o + 1], P[o + 2]) - Math.min(P[o], P[o + 1], P[o + 2]) > 60) col++; }
      }
    }
    gray = look === 'gray' || look === 'bw' || (look === 'auto' && col < seen * 0.003);     // no colour on it: grey, a smaller file
    if (gray) for (let o = 0; o < P.length; o += 4) P[o] = P[o + 1] = P[o + 2] = (P[o] * 77 + P[o + 1] * 150 + P[o + 2] * 29) >> 8;
  }
  return { out: await encode({ px: P.buffer, w, h, q: j.q, gray }), w, h, gray };
}
function grow(a, w, h, r) {                     // the highest value within r squares
  const t = new Float32Array(a.length), o = new Float32Array(a.length);
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) { let m = 0; for (let k = Math.max(0, x - r); k <= Math.min(w - 1, x + r); k++) m = Math.max(m, a[y * w + k]); t[y * w + x] = m; }
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) { let m = 0; for (let k = Math.max(0, y - r); k <= Math.min(h - 1, y + r); k++) m = Math.max(m, t[k * w + x]); o[y * w + x] = m; }
  return o;
}
