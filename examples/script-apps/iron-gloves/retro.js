// retro.js: what the QuasiOS games share (a copy goes into each game: tools/games/make_games.py).
// An early-90s screen: 320x200 pixels, a 5x7 pixel font, big gradient titles,
// a joypad on the phone (keys on a computer), chiptune sounds, and the high
// scores kept on the board (the script's /scores, /score and /live).
//
//   const R = Retro.init({a: 'PUNCH', b: 'HOOK', dpad: 'all' | 'lr' | 'ud'});
//   R.loop(update, draw)       update() 60 times a second, draw() at every frame
//   R.key('left')  held        R.hit('a')  pressed in this frame
//   keys: left right up down a b start      (computer: arrows / WASD, Z or J = A, X or K = B, Enter = start)
//   R.text(s, x, y, colour, size, align)    R.big(s, x, y, size, top, bottom)
//   R.tone(freq, ms, {type, to, vol})       R.noise(ms, vol)
//   R.hiscore(score, done)     the arcade end: initials if it is a high score, then the table
// Where to play: if the board has a screen, the page asks when it opens. On the QuasiPC's
// screen the game runs on the board (its board.lua, through main.lua) and this page becomes
// the joypad: it sends the keys held (/pad) and plays the sounds the board asks for. On the
// phone the game runs here, in update() and draw(). The choice can be changed while playing.
(function () {
  const W = 320, H = 200;
  // ---------------------------------------------------------------- 5x7 font
  const G = {
    '0': '0e11131519110e', '1': '040c040404040e', '2': '0e11010204081f', '3': '1f02040201110e',
    '4': '02060a121f0202', '5': '1f101e0101110e', '6': '0608101e11110e', '7': '1f010204080808', '8': '0e11110e11110e',
    '9': '0e11110f01020c', A: '0e1111111f1111', B: '1e11111e11111e', C: '0e11101010110e', D: '1c12111111121c',
    E: '1f10101e10101f', F: '1f10101e101010', G: '0e11101711110f', H: '1111111f111111', I: '0e04040404040e',
    J: '0702020202120c', K: '11121418141211', L: '1010101010101f', M: '111b1515111111', N: '11111915131111',
    O: '0e11111111110e', P: '1e11111e101010', Q: '0e11111115120d', R: '1e11111e141211', S: '0f10100e01011e',
    T: '1f040404040404', U: '1111111111110e', V: '11111111110a04', W: '1111111515150a', X: '11110a040a1111',
    Y: '1111110a040404', Z: '1f01020408101f', ' ': '00000000000000', '!': '04040404040004', '.': '00000000000c0c',
    ',': '000000000c0408', ':': '000c0c000c0c00', '-': '0000001f000000', '?': '0e110102040004', "'": '0c040800000000',
    '/': '00010204081000', '%': '18190204081303', '+': '0004041f040400', '<': '02040810080402', '>': '08040201020408',
    '=': '00001f001f0000', '(': '02040808080402', ')': '08040202020408', '*': '0004150e150400', '#': '0a0a1f0a1f0a0a',
  };
  const atlas = {};
  function glyphs(col) {                          // the font in one colour, made once
    if (atlas[col]) return atlas[col];
    const keys = Object.keys(G), c = document.createElement('canvas');
    c.width = keys.length * 6; c.height = 7;
    const x = c.getContext('2d');
    x.fillStyle = col;
    const idx = {};
    keys.forEach((k, i) => {
      idx[k] = i;
      for (let r = 0; r < 7; r++) {
        const v = parseInt(G[k].substr(r * 2, 2), 16);
        for (let b = 0; b < 5; b++) if (v & (16 >> b)) x.fillRect(i * 6 + b, r, 1, 1);
      }
    });
    return atlas[col] = { c, idx };
  }

  // ---------------------------------------------------------------- the page: screen and joypad
  const css = `
  html,body{margin:0;background:#000;color:#ccc;font:14px system-ui,sans-serif;overscroll-behavior:none}
  #rg{max-width:820px;margin:0 auto;user-select:none;-webkit-user-select:none;-webkit-touch-callout:none}
  #rs{display:block;width:100%;aspect-ratio:320/200;image-rendering:pixelated;image-rendering:crisp-edges;background:#000;outline:none;touch-action:none}
  #rp{display:flex;justify-content:space-between;align-items:center;padding:14px 10px 10px;touch-action:none;gap:10px}
  .rd{position:relative;width:132px;height:132px;flex:none}
  .rk{position:absolute;background:#1b1b22;border:2px solid #333;border-radius:10px;color:#777;display:flex;align-items:center;justify-content:center;font:700 18px system-ui}
  .rk.on{background:#3a3a48;color:#fff}
  .rab{display:flex;gap:14px;align-items:center}
  .rb{width:66px;height:66px;border-radius:50%;border:3px solid #0006;display:flex;align-items:center;justify-content:center;flex-direction:column;font:800 20px system-ui;color:#000}
  .rb small{font:700 9px system-ui;letter-spacing:.5px}
  .rb.on{filter:brightness(1.5);transform:scale(.94)}
  #rm{display:flex;justify-content:space-between;padding:0 12px 10px;font-size:12px;color:#666}
  #rm button{background:none;border:1px solid #333;border-radius:8px;color:#888;padding:5px 10px}
  #rg{position:relative}
  #rc{position:absolute;left:0;top:0;width:100%;aspect-ratio:320/200;background:#000d;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:12px;font:600 15px system-ui;color:#ddd}
  #rc button{width:min(78%,340px);padding:14px 10px;border-radius:12px;border:2px solid #444;background:#1b1b22;color:#fff;font:700 17px system-ui}
  #rc button.p{border-color:#ffd000}
  #rm .rw{margin-left:auto;margin-right:8px}
  @media (min-width:700px) and (hover:hover){#rp{display:none}}`;
  const KEYS = { ArrowLeft: 'left', ArrowRight: 'right', ArrowUp: 'up', ArrowDown: 'down', a: 'left', d: 'right', w: 'up', s: 'down',
    z: 'a', j: 'a', x: 'b', k: 'b', Enter: 'start', ' ': 'start', p: 'pause' };

  function init(o) {
    o = Object.assign({ a: 'A', b: 'B', dpad: 'all', ca: '#ff3a2e', cb: '#ffc21a' }, o || {});
    const st = document.createElement('style'); st.textContent = css; document.head.appendChild(st);
    const root = document.createElement('div'); root.id = 'rg';
    const dp = { all: ['up', 'left', 'right', 'down'], lr: ['left', 'right'], ud: ['up', 'down'] }[o.dpad];
    const pos = { up: [44, 0, 44, 44, '▲'], down: [44, 88, 44, 44, '▼'], left: [0, 44, 44, 44, '◀'], right: [88, 44, 44, 44, '▶'] };
    if (o.dpad == 'lr') { pos.left = [0, 30, 62, 72, '◀']; pos.right = [70, 30, 62, 72, '▶'] }
    if (o.dpad == 'ud') { pos.up = [30, 0, 72, 62, '▲']; pos.down = [30, 70, 72, 62, '▼'] }
    root.innerHTML = `<canvas id="rs" width="${W}" height="${H}" tabindex="0"></canvas>
      <div id="rp"><div class="rd">${dp.map(k => `<div class="rk" data-k="${k}" style="left:${pos[k][0]}px;top:${pos[k][1]}px;width:${pos[k][2]}px;height:${pos[k][3]}px">${pos[k][4]}</div>`).join('')}</div>
      <div class="rab">${o.b ? `<div class="rb" data-k="b" style="background:${o.cb};margin-top:34px">B<small>${o.b}</small></div>` : ''}<div class="rb" data-k="a" style="background:${o.ca}">A<small>${o.a}</small></div></div></div>
      <div id="rm"><span>${o.help || 'Computer: arrows, Z = A, X = B, Enter = start'}</span><button id="rmw" class="rw" hidden>Play on: phone</button><button id="rmu">Sound: on</button></div>`;
    document.body.appendChild(root);
    const cv = root.querySelector('#rs'), ctx = cv.getContext('2d');
    ctx.imageSmoothingEnabled = false;
    const held = {}, was = {}, pads = new Map();
    let muted = false;
    // keys
    addEventListener('keydown', e => { const k = KEYS[e.key] || KEYS[e.key.toLowerCase()]; if (k) { held[k] = true; e.preventDefault(); unlock() } });
    addEventListener('keyup', e => { const k = KEYS[e.key] || KEYS[e.key.toLowerCase()]; if (k) { held[k] = false; e.preventDefault() } });
    addEventListener('blur', () => { for (const k in held) held[k] = false });
    // the joypad: every finger is followed, it can slide from one key to the next
    const pad = root.querySelector('#rp');
    function under(x, y) { const el = document.elementFromPoint(x, y); const b = el && el.closest('[data-k]'); return b ? b.dataset.k : null }
    function sync() {
      const on = new Set(pads.values());
      pad.querySelectorAll('[data-k]').forEach(b => { const k = b.dataset.k; b.classList.toggle('on', on.has(k)); });
      for (const k of ['up', 'down', 'left', 'right', 'a', 'b']) held['p' + k] = on.has(k);
    }
    pad.addEventListener('pointerdown', e => { e.preventDefault(); unlock(); pad.setPointerCapture(e.pointerId); pads.set(e.pointerId, under(e.clientX, e.clientY)); sync() });
    pad.addEventListener('pointermove', e => { if (pads.has(e.pointerId)) { pads.set(e.pointerId, under(e.clientX, e.clientY)); sync() } });
    for (const ev of ['pointerup', 'pointercancel']) pad.addEventListener(ev, e => { pads.delete(e.pointerId); sync() });
    cv.addEventListener('pointerdown', e => { e.preventDefault(); unlock(); cv.focus(); held.ptap = true; R.tapX = (e.offsetX / cv.clientWidth) * W; R.tapY = (e.offsetY / cv.clientHeight) * H });
    cv.addEventListener('pointerup', () => held.ptap = false);
    const mu = root.querySelector('#rmu');
    mu.onclick = () => { muted = !muted; mu.textContent = 'Sound: ' + (muted ? 'off' : 'on') };

    // sound: square and triangle waves, noise, like the sound chips of the time
    let ac = null;
    function unlock() { if (!ac) { try { ac = new (window.AudioContext || window.webkitAudioContext)() } catch (e) { } } if (ac && ac.state == 'suspended') ac.resume() }
    function tone(f, ms, p) {
      if (!ac || muted) return;
      p = p || {};
      const t = ac.currentTime, os = ac.createOscillator(), g = ac.createGain();
      os.type = p.type || 'square'; os.frequency.setValueAtTime(f, t);
      if (p.to) os.frequency.exponentialRampToValueAtTime(Math.max(20, p.to), t + ms / 1000);
      g.gain.setValueAtTime((p.vol || 0.12), t + (p.at || 0)); g.gain.exponentialRampToValueAtTime(0.001, t + (p.at || 0) + ms / 1000);
      os.connect(g); g.connect(ac.destination); os.start(t + (p.at || 0)); os.stop(t + (p.at || 0) + ms / 1000 + 0.02);
    }
    let nbuf = null;
    function noise(ms, vol, lp) {
      if (!ac || muted) return;
      if (!nbuf) { nbuf = ac.createBuffer(1, ac.sampleRate, ac.sampleRate); const d = nbuf.getChannelData(0); for (let i = 0; i < d.length; i++) d[i] = Math.random() * 2 - 1 }
      const t = ac.currentTime, s = ac.createBufferSource(), g = ac.createGain(), f = ac.createBiquadFilter();
      s.buffer = nbuf; f.type = 'lowpass'; f.frequency.value = lp || 3000;
      g.gain.setValueAtTime(vol || 0.2, t); g.gain.exponentialRampToValueAtTime(0.001, t + ms / 1000);
      s.connect(f); f.connect(g); g.connect(ac.destination); s.start(t); s.stop(t + ms / 1000 + 0.02);
    }
    let hos = null, hg = null;
    function hum(f, vol, type) {                    // a continuous sound (an engine): hum(0) stops it
      if (!ac) return;
      if (!f || muted) { if (hg) hg.gain.setTargetAtTime(0, ac.currentTime, 0.05); return }
      if (!hos) {
        hos = ac.createOscillator(); hg = ac.createGain(); const lp = ac.createBiquadFilter();
        hos.type = type || 'sawtooth'; lp.type = 'lowpass'; lp.frequency.value = 900; hg.gain.value = 0;
        hos.connect(lp); lp.connect(hg); hg.connect(ac.destination); hos.start();
      }
      hos.frequency.setTargetAtTime(f, ac.currentTime, 0.04);
      hg.gain.setTargetAtTime(vol === undefined ? 0.05 : vol, ac.currentTime, 0.05);
    }
    function jingle(notes, step, type) { notes.forEach((n, i) => n && tone(n, step * 0.9, { type: type || 'square', at: i * step / 1000, vol: 0.09 })) }

    // ---------------------------------------------------------------- drawing
    function text(s, x, y, col, size, align, shadow) {
      s = String(s).toUpperCase(); size = size || 1;
      const g = glyphs(col || '#fff'), w = s.length * 6 * size - size;
      if (align == 'c') x -= w / 2 | 0; else if (align == 'r') x -= w;
      if (shadow) text(s, x + size, y + size, shadow, size);
      for (let i = 0; i < s.length; i++) {
        const k = g.idx[s[i]];
        if (k !== undefined) ctx.drawImage(g.c, k * 6, 0, 5, 7, x + i * 6 * size, y, 5 * size, 7 * size);
      }
      return w;
    }
    const bigc = document.createElement('canvas'), bx = bigc.getContext('2d');
    const blk = document.createElement('canvas'), kx = blk.getContext('2d');
    function big(s, x, y, size, top, bottom) {       // a gradient title with a dark outline, centred on x
      s = String(s).toUpperCase();
      const w = s.length * 6 * size, h = 7 * size, g = glyphs('#fff');
      for (const [c, cx] of [[bigc, bx], [blk, kx]]) {
        c.width = w; c.height = h; cx.imageSmoothingEnabled = false;
        for (let i = 0; i < s.length; i++) { const k = g.idx[s[i]]; if (k !== undefined) cx.drawImage(g.c, k * 6, 0, 5, 7, i * 6 * size, 0, 5 * size, 7 * size) }
        cx.globalCompositeOperation = 'source-in';
      }
      const gr = bx.createLinearGradient(0, 0, 0, h); gr.addColorStop(0, top || '#fff3a0'); gr.addColorStop(0.5, bottom || '#ff8a00'); gr.addColorStop(1, '#c0300a');
      bx.fillStyle = gr; bx.fillRect(0, 0, w, h); kx.fillStyle = '#100808'; kx.fillRect(0, 0, w, h);
      bx.globalCompositeOperation = kx.globalCompositeOperation = 'source-over';
      const ox = (x - w / 2) | 0, o = Math.max(1, size >> 1);
      for (const [dx, dy] of [[-o, 0], [o, 0], [0, -o], [0, o], [o, o], [-o, o], [o, -o], [-o, -o], [o + 1, o + 1]]) ctx.drawImage(blk, ox + dx, y + dy);
      ctx.drawImage(bigc, ox, y);
    }

    // ---------------------------------------------------------------- the loop
    let upd = null, drw = null, acc = 0, last = 0, paused = false;
    function frame(t) {
      requestAnimationFrame(frame);
      if (board) { last = 0; return boardFrame() }
      if (!last) last = t;
      acc += Math.min(100, t - last); last = t;
      if (paused) { acc = 0; return }
      while (acc >= 1000 / 60) {
        acc -= 1000 / 60;
        upd && upd();
        for (const k of ['left', 'right', 'up', 'down', 'a', 'b', 'start', 'tap']) was[k] = R.key(k);
        R.t++;
      }
      drw && drw();
    }
    document.addEventListener('visibilitychange', () => { paused = document.hidden; for (const k in held) held[k] = false; if (paused) hum(0); if (paused && board) { sent = -1; busy = false; padSend() } });

    // ---------------------------------------------------------------- the high scores, on the board
    let scores = [], lastName = 'AAA', liveAt = 0;
    const api = (p, a) => window.qa ? qa.post(p, '', a) : Promise.reject();
    function loadScores() { return (window.qa ? qa.get('/scores') : Promise.reject()).then(r => { scores = Array.isArray(r.list) ? r.list : []; if (r.last) lastName = r.last; return scores }).catch(() => scores) }
    function live(s, playing) { const n = Date.now(); if (n - liveAt > 1000 || !playing) { liveAt = n; api('/live', { s: s | 0, p: playing ? 1 : 0 }).catch(() => { }) } }
    // the arcade end: if the score enters the table, three initials (up/down: the letter, left/right or A: next)
    const ABC = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ';
    let ent = null;
    function hiscore(score, done) {
      live(score, false);
      const enters = score > 0 && (scores.length < 10 || score > scores[scores.length - 1].s);
      ent = { score, done, on: enters, pos: 0, name: lastName.padEnd(3, 'A').slice(0, 3).split(''), rank: -1, shown: R.t };
      if (!enters) ent.finished = true;
    }
    function hiUpdate() {                            // true while it is showing
      if (!ent) return false;
      if (ent.on) {
        const i = ABC.indexOf(ent.name[ent.pos]);
        if (R.hit('up')) { ent.name[ent.pos] = ABC[(i + 1) % ABC.length]; tone(660, 40) }
        if (R.hit('down')) { ent.name[ent.pos] = ABC[(i + ABC.length - 1) % ABC.length]; tone(520, 40) }
        if (R.hit('left') && ent.pos > 0) { ent.pos--; tone(440, 40) }
        if (R.hit('right') || R.hit('a') || R.hit('start')) {
          tone(880, 60);
          if (++ent.pos >= 3) {
            ent.on = false; ent.finished = true; ent.shown = R.t;
            lastName = ent.name.join('');
            api('/score', { n: lastName, s: ent.score }).then(r => { if (Array.isArray(r.list)) scores = r.list; ent && (ent.rank = r.rank) }).catch(() => {
              scores = scores.concat([{ n: lastName, s: ent.score }]).sort((a, b) => b.s - a.s).slice(0, 10) });
            jingle([523, 659, 784, 1047], 90);
          }
        }
        return true;
      }
      if (R.t - ent.shown > 40 && (R.hit('a') || R.hit('start') || R.hit('tap'))) { const d = ent.done; ent = null; d && d(); return false }
      return true;
    }
    function hiDraw(title) {
      if (!ent) return;
      ctx.fillStyle = 'rgba(0,0,0,.78)'; ctx.fillRect(0, 0, W, H);
      if (ent.on) {
        big('NEW RECORD', W / 2, 26, 3);
        text('SCORE ' + ent.score, W / 2, 62, '#fff', 2, 'c');
        text('YOUR INITIALS', W / 2, 92, '#aaa', 1, 'c');
        for (let i = 0; i < 3; i++) {
          const x = W / 2 - 40 + i * 30;
          text(ent.name[i], x, 108, i == ent.pos ? '#ffd000' : '#fff', 4);
          if (i == ent.pos && (R.t >> 4) % 2) ctx.fillStyle = '#ffd000', ctx.fillRect(x, 140, 20, 3);
        }
        text('UP/DOWN: LETTER   A: NEXT', W / 2, 168, '#888', 1, 'c');
        return;
      }
      text(title || 'BEST PLAYERS', W / 2, 14, '#ffd000', 2, 'c');
      const list = scores.length ? scores : [];
      list.slice(0, 10).forEach((r, i) => {
        const me = r.n == lastName && r.s == ent.score;
        const c = me && (R.t >> 3) % 2 ? '#ffd000' : i == 0 ? '#fff' : '#bbb';
        text((i + 1 + '.').padStart(3, ' ') + ' ' + r.n.padEnd(3, ' '), 74, 40 + i * 13, c, 1);
        text(String(r.s), 246, 40 + i * 13, c, 1, 'r');
      });
      if (!list.length) text('NO SCORES YET', W / 2, 90, '#888', 1, 'c');
      text('YOUR SCORE ' + ent.score, W / 2, 176, '#fff', 1, 'c');
      if ((R.t >> 5) % 2) text('PRESS A', W / 2, 188, '#ffd000', 1, 'c');
    }

    // ---------------------------------------------------------------- played on the QuasiPC's screen: this page is the joypad
    let board = false, bst = { st: 'title', s: 0, hi: 0 }, sent = -1, sentAt = 0, busy = false, lost = 0;
    const PADK = ['left', 'right', 'up', 'down', 'a', 'b', 'start'];
    const SFX = {
      s: () => jingle([523, 659, 784], 80), o: () => jingle([392, 330, 262, 196], 160, 'triangle'),
      r: () => jingle([523, 659, 784, 1047], 90), p: () => jingle([660, 880, 1100], 80),
      b: () => tone(660, 40), g: () => tone(990, 300, { vol: 0.1 }), w: () => noise(70, 0.07, 5000),
      d: () => noise(160, 0.08, 3000), j: () => tone(300, 120, { to: 600, type: 'triangle', vol: 0.06 }),
      h: () => { noise(120, 0.3, 1200); tone(110, 120, { to: 60, vol: 0.15 }) },
      k: () => { noise(300, 0.35, 900); tone(90, 250, { to: 40, vol: 0.2 }) },
      x: () => { noise(300, 0.3, 900); tone(200, 300, { to: 60, vol: 0.15 }) },
      c: () => { tone(300, 60, { type: 'square', vol: 0.08 }); tone(900, 80, { type: 'triangle', at: 0.05, vol: 0.07 }) },
    };
    function padSend() {
      let k = 0;
      if (!paused) PADK.forEach((n, i) => { if (R.key(n) || (n == 'a' && held.pa)) k |= 1 << i });
      const now = Date.now();
      if (busy || (k == sent && now - sentAt < 300)) return;
      busy = true; sent = k; sentAt = now;
      qa.get('/pad', { k }).then(r => {
        busy = false; lost = 0; bst = r;
        for (const c of r.e || '') SFX[c] && SFX[c]();
        hum(r.hum || 0, 0.05, o.engine || 'sawtooth');
      }).catch(() => { busy = false; if (++lost > 5) hum(0) });
    }
    function boardFrame() {
      padSend();
      ctx.fillStyle = '#05050a'; ctx.fillRect(0, 0, W, H);
      big(o.title || document.title.toUpperCase(), W / 2, 22, 3);
      text('PLAYING ON THE QUASIPC SCREEN', W / 2, 70, '#aaa', 1, 'c');
      const say = { title: 'PRESS A TO START', play: '', over: 'GAME OVER', name: 'YOUR INITIALS: UP/DOWN, A', table: 'PRESS A' }[bst.st] || '';
      text(String(bst.s || 0), W / 2, 92, '#fff', 4, 'c');
      if (say) text(say, W / 2, 140, '#ffd000', 1, 'c');
      if (bst.hi) text('RECORD ' + bst.hi, W / 2, 158, '#888', 1, 'c');
      if (lost > 5) text('THE QUASIPC DOES NOT ANSWER', W / 2, 182, '#ff5040', 1, 'c');
      R.t++;
    }
    function setBoard(on) {
      if (!window.qa) return;
      qa.get('/mode', { m: on ? 'board' : 'phone' }).then(r => {
        board = on && !!(r && r.ok);
        if (on && !board) qa.toast('The QuasiPC can\'t show the game now: playing on the phone', true);
        mw.textContent = 'Play on: ' + (board ? 'QuasiPC' : 'phone');
        sent = -1; hum(0);
        for (const k in held) held[k] = false;
      }).catch(() => { });
    }
    const mw = root.querySelector('#rmw');
    mw.onclick = () => { unlock(); setBoard(!board) };
    if (window.qa) qa.get('/info').then(r => {           // a screen on the board: ask where to play
      if (!r || !r.screen) return;
      mw.hidden = false;
      const ov = document.createElement('div'); ov.id = 'rc';
      ov.innerHTML = '<div>Where do you want to play?</div><button class="p" data-m="1">📺 On the QuasiPC screen</button><button data-m="0">📱 On this phone</button><div style="font-size:12px;color:#888">On the QuasiPC, this phone is the joypad</div>';
      root.insertBefore(ov, root.firstChild);
      ov.querySelectorAll('button').forEach(b => b.onclick = e => { e.stopPropagation(); unlock(); ov.remove(); setBoard(b.dataset.m == '1') });
    }).catch(() => { });

    const R = {
      W, H, ctx, cv, t: 0, tapX: 0, tapY: 0,
      key: k => k == 'tap' ? !!held.ptap : !!(held[k] || held['p' + k] || (k == 'start' && (held.pa)) ),
      hit: k => R.key(k) && !was[k],
      loop(u, d) { upd = u; drw = d; requestAnimationFrame(frame) },
      text, big, tone, noise, jingle, hum, unlock,
      rnd: (a, b) => a + Math.random() * (b - a), irnd: (a, b) => a + Math.floor(Math.random() * (b - a + 1)),
      clamp: (v, a, b) => v < a ? a : v > b ? b : v, lerp: (a, b, k) => a + (b - a) * k,
      loadScores, live, hiscore, hiUpdate, hiDraw, get scores() { return scores }, get best() { return scores.length ? scores[0].s : 0 },
      image(src) { const i = new Image(); i.src = src; return i },
    };
    loadScores();
    cv.focus();
    return R;
  }
  window.Retro = { init };
})();
