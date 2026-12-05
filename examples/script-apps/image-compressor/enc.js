// Image Compressor: the encoders. They run on the phone or PC that opened the page (in a
// Worker when the browser allows it, else on the page itself), never on the board.
// MozJPEG and libwebp (Squoosh, via jSquash: Apache-2.0), OxiPNG (jSquash), UPNG.js (MIT).
const JPEG = {
  quality: 75, baseline: false, arithmetic: false, progressive: true, optimize_coding: true,
  smoothing: 0, color_space: 3, quant_table: 3, trellis_multipass: false, trellis_opt_zero: false,
  trellis_opt_table: false, trellis_loops: 1, auto_subsample: true, chroma_subsample: 2,
  separate_chroma_quality: false, chroma_quality: 75,
};
const WEBP = {
  quality: 75, target_size: 0, target_PSNR: 0, method: 4, sns_strength: 50, filter_strength: 60,
  filter_sharpness: 0, filter_type: 1, partitions: 0, segments: 4, pass: 1, show_compressed: 0,
  preprocessing: 0, autofilter: 0, partition_limit: 0, alpha_compression: 1, alpha_filtering: 1,
  alpha_quality: 100, lossless: 0, exact: 0, image_hint: 0, emulate_jpeg_size: 0, thread_level: 0,
  low_memory: 0, near_lossless: 100, use_delta_palette: 0, use_sharp_yuv: 0,
};
let jp, wp, ox, up;
const jpeg = () => jp ||= import('./mozjpeg_enc.js').then(m => m.default({ noInitialRun: true }));
const webp = () => wp ||= import('./webp_enc.js').then(m => m.default({ noInitialRun: true }));
const oxi = () => ox ||= import('./squoosh_oxipng.js').then(async m => { await m.default(); return m; });
const upng = () => up ||= import('./upng.js').then(m => m.default);

// j = {fmt: "jpeg" | "webp" | "png" (lossless) | "png8" (256 colours), q: quality 1-100,
//      w, h, px: RGBA pixels (ArrayBuffer)  or, for "png" only, bytes: a PNG file to squeeze}
export async function encode(j) {
  try { return await run(j); }
  catch (e) { jp = wp = ox = up = undefined; throw e; }   // an encoder that failed (memory) starts afresh next time
}
async function run(j) {
  let out;
  if (j.fmt === 'jpeg') out = (await jpeg()).encode(new Uint8ClampedArray(j.px), j.w, j.h, { ...JPEG, quality: j.q, chroma_quality: j.q });
  else if (j.fmt === 'webp') out = (await webp()).encode(new Uint8ClampedArray(j.px), j.w, j.h, { ...WEBP, quality: j.q });
  else if (j.fmt === 'png') {
    const o = await oxi();
    out = j.bytes ? o.optimise(new Uint8Array(j.bytes), 2, false, true)
                  : o.optimise_raw(new Uint8ClampedArray(j.px), j.w, j.h, 2, false, true);
  } else if (j.fmt === 'png8') {
    const png = (await upng()).encode([j.px], j.w, j.h, 256);
    out = (await oxi()).optimise(new Uint8Array(png), 2, false, true);
  } else throw new Error('unknown format ' + j.fmt);
  if (!out || !out.length) throw new Error('the encoder gave nothing');
  return out.slice();                    // a copy of its own (not a view of the encoder's memory)
}

// The whole picture in here (a Worker): decoded, turned, made smaller, encoded. The page only
// sends the file and gets the result: the pixels (4 bytes each: 200 MB for 50 MP) never sit on
// the page, and the Worker can be closed afterwards to give all of it back.
// j = {bytes: the file (ArrayBuffer), fmt, q, raw: keep the colours as they are (ICC),
//      orient: the EXIF orientation to apply here (1: none), max: longest side (0: any),
//      maxmp: at most so many megapixels, white: no transparency (JPEG)}
export async function encodeImage(j) {
  let img;
  try { img = await bitmapOf(new Blob([j.bytes]), j.raw); }
  catch (e) { throw new Error("can't open the picture: damaged, or a kind this browser doesn't know"); }
  j.bytes = null;
  const p = pixelsOf(img, j.orient, j.max, j.maxmp, j.white);
  img.close && img.close();
  const out = await encode({ fmt: j.fmt, q: j.q, w: p.w, h: p.h, px: p.px });
  return { out, w: p.w, h: p.h };
}
async function bitmapOf(blob, raw) {
  const o = { imageOrientation: 'from-image' };
  if (raw) o.colorSpaceConversion = 'none';
  try { return await createImageBitmap(blob, o); } catch (e) {}
  return await createImageBitmap(blob);
}
function pixelsOf(img, orient, max, maxmp, white) {
  let w = img.width, h = img.height;
  const swap = orient >= 5; if (swap) [w, h] = [h, w];
  let k = max && Math.max(w, h) > max ? max / Math.max(w, h) : 1;
  if (w * h * k * k > maxmp * 1e6) k = Math.sqrt(maxmp * 1e6 / (w * h));
  const cw = Math.max(1, Math.round(w * k)), ch = Math.max(1, Math.round(h * k));
  const c = new OffscreenCanvas(cw, ch), x = c.getContext('2d', { willReadFrequently: true });
  x.imageSmoothingEnabled = true; x.imageSmoothingQuality = 'high';
  const M = { 2: [-1, 0, 0, 1, cw, 0], 3: [-1, 0, 0, -1, cw, ch], 4: [1, 0, 0, -1, 0, ch], 5: [0, 1, 1, 0, 0, 0],
              6: [0, 1, -1, 0, cw, 0], 7: [0, -1, -1, 0, cw, ch], 8: [0, -1, 1, 0, 0, ch] }[orient];
  if (white) { x.fillStyle = '#fff'; x.fillRect(0, 0, cw, ch); }
  if (M) x.setTransform(...M);
  x.drawImage(img, 0, 0, swap ? ch : cw, swap ? cw : ch);
  const d = x.getImageData(0, 0, cw, ch);
  c.width = c.height = 1;
  return { w: cw, h: ch, px: d.data.buffer };
}
// Can this Worker do it? A tiny JPEG with "turned" in its EXIF: decoded and drawn here.
export async function probe(bytes) {
  if (typeof OffscreenCanvas != 'function' || typeof createImageBitmap != 'function') return { ok: false };
  const img = await bitmapOf(new Blob([bytes]), false);
  const c = new OffscreenCanvas(2, 2); c.getContext('2d').drawImage(img, 0, 0);
  const r = { ok: true, turns: img.width === 1 };
  img.close && img.close();
  return r;
}

// How fast is this device? MozJPEG on a 1024 x 768 photo-like picture, in ms (the first run
// loads the encoder and warms it up: not counted).
export async function bench() {
  const w = 1024, h = 768, px = new Uint8ClampedArray(w * h * 4);
  let s = 12345;
  for (let y = 0, i = 0; y < h; y++) for (let x = 0; x < w; x++, i += 4) {
    s = (s * 1103515245 + 12345) & 0x7fffffff;
    const n = (s >> 16) % 25 - 12, v = 128 + 90 * Math.sin(x / 37) * Math.cos(y / 53);
    px[i] = v + n; px[i + 1] = (x * 255 / w) + n; px[i + 2] = (y * 255 / h) - n; px[i + 3] = 255;
  }
  const m = await jpeg();
  m.encode(px.subarray(0, 64 * 64 * 4), 64, 64, JPEG);
  const t = performance.now();
  m.encode(px, w, h, JPEG);
  return performance.now() - t;
}
