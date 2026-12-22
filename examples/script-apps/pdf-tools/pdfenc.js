// PDF Tools: the pictures of a PDF made smaller (MozJPEG). It runs on the phone or PC, in a
// Worker when the browser allows it (else on the page), never on the board.
// Copyright 2026 Zapirio. Licensed under the Apache License, Version 2.0.
const JPEG = {
  quality: 70, baseline: false, arithmetic: false, progressive: true, optimize_coding: true,
  smoothing: 0, color_space: 3, quant_table: 3, trellis_multipass: false, trellis_opt_zero: false,
  trellis_opt_table: false, trellis_loops: 1, auto_subsample: true, chroma_subsample: 2,
  separate_chroma_quality: false, chroma_quality: 70,
};
let jp;
const jpeg = () => jp ||= import('./mozjpeg_enc.js').then(m => m.default({ noInitialRun: true }));
const canvas = (w, h) => typeof OffscreenCanvas === 'function' ? new OffscreenCanvas(w, h) : Object.assign(document.createElement('canvas'), { width: w, height: h });

// RGBA pixels -> JPEG bytes. gray: a one-channel JPEG (for DeviceGray pictures and pages)
export async function encodePx(j) {
  try {
    const out = (await jpeg()).encode(new Uint8ClampedArray(j.px), j.w, j.h, { ...JPEG, quality: j.q, chroma_quality: j.q, color_space: j.gray ? 1 : 3 });
    if (!out || !out.length) throw new Error('the encoder gave nothing');
    return out.slice();
  } catch (e) { jp = undefined; throw e; }   // after a failure (memory) it starts afresh
}

// A picture of the PDF: a JPEG (bytes) or raw pixels (raw: 1 or 3 bytes a pixel), made at most
// `max` pixels on its longest side and encoded again at quality q.
// j = { bytes | raw, comps, w, h, max, q, gray } -> { out, w, h }
export async function recompress(j) {
  let src, w = j.w, h = j.h;
  if (j.bytes) {
    try { src = await createImageBitmap(new Blob([j.bytes], { type: 'image/jpeg' }), { imageOrientation: 'none' }); }
    catch (e) { src = await createImageBitmap(new Blob([j.bytes], { type: 'image/jpeg' })); }
    w = src.width; h = src.height;
  } else {
    const r = new Uint8Array(j.raw), id = new ImageData(w, h), d = id.data, c = j.comps;
    for (let i = 0, o = 0; i < w * h; i++, o += 4) {
      const p = i * c;
      if (c === 1) d[o] = d[o + 1] = d[o + 2] = r[p]; else { d[o] = r[p]; d[o + 1] = r[p + 1]; d[o + 2] = r[p + 2]; }
      d[o + 3] = 255;
    }
    src = id;
  }
  const s = Math.min(1, j.max / Math.max(w, h)), W = Math.max(1, Math.round(w * s)), H = Math.max(1, Math.round(h * s));
  let px;
  if (src instanceof ImageData && s === 1) px = src.data;
  else {
    const cv = canvas(W, H), g = cv.getContext('2d');
    g.imageSmoothingQuality = 'high';
    if (src instanceof ImageData) { const t = canvas(w, h); t.getContext('2d').putImageData(src, 0, 0); g.drawImage(t, 0, 0, W, H); }
    else g.drawImage(src, 0, 0, W, H);
    px = g.getImageData(0, 0, W, H).data;
  }
  if (src.close) src.close();
  const out = await encodePx({ px: px.buffer, w: W, h: H, q: j.q, gray: j.gray });
  return { out, w: W, h: H };
}

// the scanner (scan.js), through the same Worker; it is loaded at the first photo
let sc;
const scan = () => sc ||= import('./scan.js').catch(e => { sc = undefined; throw e; });
export const findPaper = async j => (await scan()).findPaper(j);
export const cropPaper = async j => (await scan()).cropPaper(j);
export const cleanPaper = async j => (await scan()).cleanPaper(j, encodePx);
