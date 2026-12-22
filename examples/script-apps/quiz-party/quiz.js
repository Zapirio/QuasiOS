// Quiz Party: the page. Three ways to use it: Play (answer), Host (pick the quiz, start, next),
// Big screen (everything large, for a TV or a computer). Each phone asks the board what is
// happening (/state) a little more than once a second; the board decides the time and the scores.
// Copyright 2026 Zapirio. Licensed under the Apache License, Version 2.0.
'use strict';
const $ = id => document.getElementById(id);
const esc = s => String(s == null ? '' : s).replace(/[&<>"']/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
const BASE = new URL('f/', location.href).href;
const LET = ['A', 'B', 'C', 'D'];
const ORD = n => n + (n % 100 >= 11 && n % 100 <= 13 ? 'th' : ['th', 'st', 'nd', 'rd'][n % 10] || 'th');
let ROLE = null, ME = null, HK = null, ST = null, shown = '', endAt = 0, busy = false;

// ---------- asking the board ----------
async function poll() {
  try {
    const a = {}, me = ME;
    if (ME) { a.p = ME.id; a.k = ME.key; }
    if (HK) a.h = HK;
    const s = await qa.get('/state', a);
    if (me === ME) {                     // else: joined (or left) while it was asking, this answer is old
      ST = s;
      if (ST.left != null) endAt = performance.now() + ST.left;
      if (ROLE === 'play' && ME && !ST.you) { ME = null; show('start'); $('joinE').textContent = 'You are out of the game: join again'; }
      draw();
    }
  } catch (e) {}
  setTimeout(poll, ROLE === 'host' ? 900 : 700);
}
function show(id) { ['start', 'play', 'host', 'wrapTv'].forEach(k => $(k).hidden = k !== id); }
function bar() { const p = ST && ST.dur ? Math.max(0, Math.min(1, (endAt - performance.now()) / (ST.ph === 'ready' ? 3000 : ST.dur))) : 0; return '<div class="bar"><i style="width:' + (p * 100).toFixed(1) + '%"></i></div>'; }
setInterval(() => { document.querySelectorAll('.bar i').forEach(i => { const p = ST && ST.dur ? Math.max(0, Math.min(1, (endAt - performance.now()) / (ST.ph === 'ready' ? 3000 : ST.dur))) : 0; i.style.width = (p * 100).toFixed(1) + '%'; }); }, 250);
function list(rows, me) {
  return '<div class="list">' + rows.map(r => '<div class="r' + (me && r.n === me ? ' me' : '') + '"><span>' + r.r + '.</span><span class="n">' + esc(r.n) + '</span>' +
    (r.g ? '<span class="hint" style="margin:0">+' + r.g + '</span>' : '') + '<span class="p">' + r.s + '</span></div>').join('') + '</div>';
}
function answers(s, mine, active) {
  return '<div class="ans">' + s.opts.map((o, i) => {
    const n = i + 1;
    let cls = 'o' + n;
    if (s.ph === 'reveal' && n !== s.ok) cls += ' dim';
    if (mine === n) cls += ' pick';
    const extra = s.ph === 'reveal' && s.counts ? '<span style="margin-left:auto;opacity:.9">' + (s.counts[i] || 0) + '</span>' : '';
    return '<button class="' + cls + '" data-a="' + n + '"' + (active ? '' : ' disabled') + '><b>' + LET[i] + '</b><span>' + esc(o) + '</span>' + extra + '</button>';
  }).join('') + '</div>';
}

// ---------- a player ----------
$('joinB').onclick = async () => {
  const name = $('name').value.trim();
  if (!name) { $('joinE').textContent = 'Write your name'; return; }
  $('joinE').textContent = '';
  try { ME = await qa.post('/join', { name }); ROLE = 'play'; shown = ''; show('play'); draw(); }
  catch (e) { $('joinE').textContent = e.message; }
};
$('name').onkeydown = e => { if (e.key === 'Enter') $('joinB').onclick(); };
function drawPlay() {
  const s = ST, y = s.you || { name: ME.name };
  const key = [s.ph, s.q, y.ans, s.ph === 'lobby' || s.ph === 'board' || s.ph === 'done' ? JSON.stringify(s.list) : '', s.ph === 'ask' ? s.answered : ''].join('|');
  if (key === shown) return;
  shown = key;
  let h = '<div class="card c" style="margin-top:8px"><b>' + esc(y.name || '') + '</b> · ' + (y.score || 0) + ' points' + (s.ph !== 'lobby' && y.rank ? ' · ' + ORD(y.rank) : '') + '</div>';
  if (s.ph === 'lobby') {
    h += '<div class="card c"><div class="big">🙌</div><h1>You\'re in!</h1><p class="sub">' + (s.host ? 'Wait for the host to start' : 'Waiting for someone to run the game') + '</p>' +
      (s.list || []).map(p => '<span class="pill' + (p.on ? '' : ' off') + '">' + esc(p.n) + '</span>').join('') + '</div>';
  } else if (s.ph === 'ready') {
    h += '<div class="card c"><p class="sub">Question ' + s.q + ' of ' + s.n + '</p><div class="big">⏳</div><h1>Get ready!</h1>' + bar() + '</div>';
  } else if (s.ph === 'ask') {
    h += '<div class="card"><p class="sub" style="margin:0">Question ' + s.q + ' of ' + s.n + '</p>' + bar() + '<div class="q">' + esc(s.text) + '</div>' + answers(s, y.ans, !y.ans) +
      (y.ans ? '<p class="c" style="margin:12px 0 0">✅ Answer sent · ' + s.answered + ' of ' + s.players + ' answered</p>' : '') + '</div>';
  } else if (s.ph === 'reveal') {
    h += '<div class="card c">' + (y.right ? '<div class="res ok">✓ Right!</div><p>+' + y.gain + ' points</p>' : y.ans ? '<div class="res no">✗ Wrong</div>' : '<div class="res no">⏰ Too late</div>') +
      '<div class="q" style="font-size:1em">' + esc(s.text) + '</div>' + answers(s, y.ans, false) + '</div>';
  } else if (s.ph === 'board') {
    h += '<div class="card"><h1 class="c">' + (y.rank ? 'You are ' + ORD(y.rank) : 'Scores') + '</h1><p class="sub c">after question ' + s.q + ' of ' + s.n + '</p>' + list(s.list || [], y.name) + '</div>';
  } else if (s.ph === 'done') {
    const medal = ['🥇', '🥈', '🥉'][(y.rank || 9) - 1] || '🎉';
    h += '<div class="card c"><div class="big">' + medal + '</div><h1>' + (y.rank ? 'You came ' + ORD(y.rank) : 'The end') + '</h1><p class="sub">' + (y.score || 0) + ' points</p>' + list(s.list || [], y.name) + '</div>';
  }
  $('play').innerHTML = h;
}
$('play').onclick = async e => {
  const b = e.target.closest('button[data-a]');
  if (!b || b.disabled || !ME || busy) return;
  busy = true;
  document.querySelectorAll('#play .ans button').forEach(x => x.disabled = true);
  b.classList.add('pick');
  try { await qa.post('/answer', { p: ME.id, k: ME.key, a: +b.dataset.a }); if (ST && ST.you) ST.you.ans = +b.dataset.a; shown = ''; draw(); }
  catch (x) { qa.toast(x.message, true); shown = ''; }
  busy = false;
};

// ---------- the host ----------
let PACKS = [], MINE = [];
async function becomeHost() {
  try { HK = (await qa.post('/host', { k: HK || '' })).key; }
  catch (e) { qa.toast(e.message, true); return false; }
  ROLE = 'host'; show('host'); shown = '';
  sendQr();
  await loadPacks();
  draw();
  return true;
}
$('hostB').onclick = becomeHost;
function joinUrl() { return location.protocol + '//' + location.host + '/'; }
function qrOf(url) { try { return QR.make(url, 'M'); } catch (e) { return null; } }
function sendQr() {
  const url = joinUrl(), Q = qrOf(url);
  if (!Q) return;
  const n = Q.size, rows = [];
  for (let y = 0; y < n; y++) { let h = ''; for (let x = 0; x < n; x += 4) { let v = 0; for (let b = 0; b < 4; b++) v = v * 2 + (x + b < n && Q.dark(x + b, y) ? 1 : 0); h += v.toString(16); } rows.push(h); }
  qa.post('/ctl', { k: HK, op: 'qr', n, rows, url: url.replace(/^https?:\/\//, '').replace(/\/$/, '') }).catch(() => {});
}
// the quizzes made here: text files in the user's folder "Quiz Party" (they can be changed in Files too)
const DIR = '/Quiz Party';
async function loadPacks() {
  try { PACKS = await (await fetch(BASE + 'packs.json')).json(); } catch (e) { PACKS = []; }
  MINE = [];
  try {
    const l = (await qa.fs.list(DIR)).filter(f => !f.d && /\.txt$/i.test(f.n)).sort((a, b) => a.n.localeCompare(b.n)).slice(0, 40);
    for (const f of l) {
      try { const text = await (await qa.fs.get(DIR + '/' + f.n)).text(); MINE.push({ file: f.n, title: f.n.replace(/\.txt$/i, ''), text, qs: fromText(text).qs }); } catch (e) {}
    }
  } catch (e) {}
  const sel = $('pack'), was = sel.value;
  sel.innerHTML = PACKS.map((p, i) => '<option value="b' + i + '">' + esc(p.title) + ' (' + p.qs.length + ')</option>').join('') +
    (MINE.length ? '<optgroup label="Made here">' + MINE.map((m, i) => '<option value="m' + i + '">' + esc(m.title) + ' (' + m.qs.length + ')</option>').join('') + '</optgroup>' : '');
  if (was && [...sel.options].some(o => o.value === was)) sel.value = was;
  howMany();
  const ew = $('edPick').value;
  $('edPick').innerHTML = '<option value="">A new quiz</option>' + MINE.map((m, i) => '<option value="' + i + '">' + esc(m.title) + '</option>').join('');
  if (ew && MINE[+ew]) $('edPick').value = ew;
}
function packQs(v) {
  if (v[0] === 'b') return PACKS[+v.slice(1)];
  const m = MINE[+v.slice(1)];
  return m && { title: m.title, qs: m.qs };
}
function howMany() {
  const p = $('pack').value ? packQs($('pack').value) : null, total = p ? p.qs.length : 0;
  const was = $('howMany').value;
  const opts = [5, 10, 15, 20, 30].filter(n => n < Math.min(total, 40));
  $('howMany').innerHTML = opts.map(n => '<option value="' + n + '">' + n + '</option>').join('') + '<option value="' + Math.min(total, 40) + '">' + (total > 40 ? '40 (the most)' : 'All (' + total + ')') + '</option>';
  $('howMany').value = [...$('howMany').options].some(o => o.value === was) ? was : (total > 10 ? '10' : String(total));
}
$('pack').onchange = howMany;
const shuffle = a => { for (let i = a.length - 1; i > 0; i--) { const j = Math.floor(Math.random() * (i + 1)); [a[i], a[j]] = [a[j], a[i]]; } return a; };
$('startB').onclick = async () => {
  const b = $('startB');
  if (b.disabled) return;
  try {
    const p = packQs($('pack').value);
    if (!p || !p.qs || !p.qs.length) { qa.toast('This quiz has no questions', true); return; }
    // the questions in a new order, and the answers too (the right one is remembered)
    const qs = shuffle(p.qs.slice()).slice(0, Math.min(40, +$('howMany').value || 10)).map(q => {
      const o = q.o.map((t, i) => ({ t, ok: q.a ? i + 1 === q.a : i === 0 }));
      shuffle(o);
      return { t: q.t, o: o.map(x => x.t), a: o.findIndex(x => x.ok) + 1 };
    });
    // to the board a few at a time: it keeps them on the microSD, and only one in its memory
    b.disabled = true;
    for (let i = 0; i < qs.length;) {
      let part = [];
      while (i + part.length < qs.length && (part.length < 1 || JSON.stringify(part.concat([qs[i + part.length]])).length < 2500)) part.push(qs[i + part.length]);
      b.textContent = 'Sending the questions… ' + Math.round(i / qs.length * 100) + '%';
      await qa.post('/ctl', { k: HK, op: 'load', i: i + 1, qs: part });
      i += part.length;
    }
    ST = await qa.post('/ctl', { k: HK, op: 'start', n: qs.length, title: p.title, dur: +$('secs').value, auto: $('auto').checked });
    shown = ''; draw();
  } catch (e) { qa.toast(e.message, true); }
  b.disabled = false; b.textContent = '▶ Start the quiz';
};
async function ctl(op, extra) {
  try { ST = await qa.post('/ctl', Object.assign({ k: HK, op }, extra || {})); shown = ''; draw(); }
  catch (e) { qa.toast(e.message, true); if (/Only the host/.test(e.message)) { HK = null; ROLE = null; show('start'); } }
}
$('letgo').onclick = async () => { await ctl('letgo'); HK = null; ROLE = null; show('start'); };
$('auto').onchange = () => { if (ST && ST.ph !== 'lobby') ctl('auto', { on: $('auto').checked }); };
function drawHost() {
  const s = ST;
  const key = [s.ph, s.q, s.answered, s.auto, JSON.stringify(s.list)].join('|');
  if (key === shown) return;
  shown = key;
  const inGame = s.ph !== 'lobby';
  $('hsetup').hidden = inGame && s.ph !== 'done';
  let h = '';
  if (s.ph === 'lobby') {
    h = '<b>' + s.players + ' players</b>' + (s.url ? ' · join at <b>' + esc(s.url) + '</b>' : '') + '<div style="margin-top:8px">' +
      (s.list || []).map(p => '<span class="pill' + (p.on ? '' : ' off') + '">' + esc(p.n) + ' <a href="#" data-kick="' + p.id + '" style="color:inherit;text-decoration:none">✕</a></span>').join('') + '</div>' +
      '<p class="hint">They open the same address (or scan the QR code on the board\'s screen) and write their name. The phone that runs the game can\'t play.</p>';
  } else {
    const what = { ready: 'Get ready', ask: 'Answering', reveal: 'The answer', board: 'Scores', done: 'The end' }[s.ph];
    h = '<p class="sub" style="margin:0">' + esc(s.title) + ' · question ' + s.q + ' of ' + s.n + ' · <b>' + what + '</b></p>' +
      (s.text && s.ph !== 'done' ? '<div class="q">' + esc(s.text) + '</div>' : '') +
      (s.ph === 'ask' ? bar() + '<p>' + s.answered + ' of ' + s.players + ' answered</p>' : '') +
      (s.ph === 'reveal' ? '<p>' + s.right + ' right · ' + LET[s.ok - 1] + ': ' + esc(s.opts[s.ok - 1]) + '</p>' : '') +
      (s.list && s.ph !== 'reveal' ? list(s.list) : '') +
      '<div class="row" style="margin-top:10px">' + (s.ph !== 'done' ? '<button class="btn pri" data-op="next">' + ({ ready: 'Ask now', ask: 'Stop: show the answer', reveal: 'Scores', board: s.q < s.n ? 'Next question' : 'The end' }[s.ph]) + ' ›</button>' : '') +
      (s.ph !== 'done' ? '<button class="btn" data-op="end">End</button>' : '<button class="btn pri" data-op="lobby">New game</button>') + '</div>' +
      (s.ph !== 'done' ? '<label style="display:flex;gap:8px;align-items:center;margin-top:10px"><input type="checkbox" id="auto2"' + (s.auto ? ' checked' : '') + '><span>Automatic</span></label>' : '');
  }
  $('hlive').innerHTML = h;
  const a2 = $('auto2'); if (a2) a2.onchange = () => ctl('auto', { on: a2.checked });
}
$('hlive').onclick = e => {
  const b = e.target.closest('[data-op]'); if (b) { ctl(b.dataset.op); return; }
  const k = e.target.closest('[data-kick]'); if (k) { e.preventDefault(); ctl('kick', { p: +k.dataset.kick }); }
};
// the quiz editor: "question / * right answer / other answers", an empty line between questions
function toText(qs) { return qs.map(q => [q.t].concat(q.o.map((o, i) => ((q.a ? i + 1 === q.a : i === 0) ? '* ' : '') + o)).join('\n')).join('\n\n'); }
function fromText(t) {
  const out = [], bad = [];
  t.replace(/\r/g, '').split(/\n\s*\n/).map(b => b.split('\n').map(l => l.trim()).filter(Boolean)).filter(b => b.length).forEach((b, i) => {
    const o = b.slice(1).map(l => ({ ok: /^\*/.test(l), t: l.replace(/^\*\s*/, '').replace(/^[-•]\s*/, '') }));
    const right = o.filter(x => x.ok).length;
    if (o.length < 2 || o.length > 4 || right !== 1) { bad.push(i + 1); return; }
    out.push({ t: b[0], o: o.map(x => x.t), a: o.findIndex(x => x.ok) + 1 });
  });
  return { qs: out, bad };
}
$('edText').oninput = () => { const r = fromText($('edText').value); $('edInfo').textContent = r.qs.length + ' questions' + (r.bad.length ? ' · to fix: question ' + r.bad.join(', ') + ' (2 to 4 answers, one with *)' : ''); };
$('edPick').onchange = () => {
  const m = MINE[+$('edPick').value];
  $('edTitle').value = m && $('edPick').value !== '' ? m.title : '';
  $('edText').value = m && $('edPick').value !== '' ? m.text : '';
  $('edText').oninput();
};
const fileName = t => t.replace(/[\\/:*?"<>|\x00-\x1f]/g, ' ').replace(/\s+/g, ' ').trim().slice(0, 40);
$('edSave').onclick = async () => {
  const r = fromText($('edText').value), title = fileName($('edTitle').value);
  if (!title) { qa.toast('Give the quiz a name', true); return; }
  if (r.bad.length) { qa.toast('Fix question ' + r.bad.join(', ') + ' first', true); return; }
  if (!r.qs.length) { qa.toast('Write at least one question', true); return; }
  const old = $('edPick').value !== '' ? MINE[+$('edPick').value] : null;
  const file = title + '.txt';
  try {
    if (!old || old.file.toLowerCase() !== file.toLowerCase()) {
      if (MINE.some(m => m.file.toLowerCase() === file.toLowerCase())) { qa.toast('There is a quiz with this name already', true); return; }
    }
    await qa.fs.put(DIR + '/' + file, toText(r.qs) + '\n', true);
    if (old && old.file !== file) await qa.fs.rm(DIR + '/' + old.file).catch(() => {});
    await loadPacks();
    const i = MINE.findIndex(m => m.file === file);
    if (i >= 0) { $('edPick').value = String(i); $('pack').value = 'm' + i; howMany(); }
    qa.toast('Saved in ' + DIR.slice(1) + ' on the microSD');
  } catch (e) { qa.toast(e.message, true); }
};
let delArm = false;
$('edDel').onclick = async () => {
  const m = $('edPick').value !== '' ? MINE[+$('edPick').value] : null; if (!m) return;
  if (!delArm) { delArm = true; $('edDel').textContent = 'Tap again'; setTimeout(() => { delArm = false; $('edDel').textContent = 'Delete'; }, 3000); return; }
  try { await qa.fs.rm(DIR + '/' + m.file); await loadPacks(); $('edPick').value = ''; $('edPick').onchange(); qa.toast('Deleted'); } catch (e) { qa.toast(e.message, true); }
};

// ---------- the big screen ----------
$('tvB').onclick = () => { ROLE = 'tv'; document.body.classList.add('tv'); show('wrapTv'); shown = ''; draw(); };
function drawTv() {
  const s = ST;
  const key = [s.ph, s.q, s.answered, s.url, JSON.stringify(s.list)].join('|');
  if (key === shown) return;
  shown = key;
  let h = '';
  if (s.ph === 'lobby') {
    h = '<div class="tl" style="margin-top:2em"><canvas id="tvqr"></canvas><div><h1 style="font-size:3em">🎉 Quiz Party</h1><p style="font-size:1.5em">Join at <b>' + esc(s.url || location.host) + '</b></p>' +
      '<p style="font-size:1.4em"><b>' + s.players + '</b> players</p><div>' + (s.list || []).map(p => '<span class="pill" style="font-size:1.2em">' + esc(p.n) + '</span>').join('') + '</div></div></div>';
  } else if (s.ph === 'ready') {
    h = '<div class="c" style="margin-top:4em"><p style="font-size:2em">Question ' + s.q + ' of ' + s.n + '</p><h1 style="font-size:4em">Get ready!</h1>' + bar() + '</div>';
  } else if (s.ph === 'ask' || s.ph === 'reveal') {
    h = '<p class="sub" style="font-size:1.3em">Question ' + s.q + ' of ' + s.n + (s.ph === 'ask' ? ' · ' + s.answered + ' of ' + s.players + ' answered' : ' · ' + s.right + ' right') + '</p>' +
      (s.ph === 'ask' ? bar() : '') + '<div class="tq">' + esc(s.text) + '</div>' + answers(s, 0, false);
  } else {
    const top = s.list || [];
    h = '<div class="c">' + (s.ph === 'done' && top[0] ? '<div style="font-size:4em">🏆</div><h1 style="font-size:3em">' + esc(top[0].n) + '</h1><p class="sub" style="font-size:1.3em">' + top[0].s + ' points</p>'
      : '<h1 style="font-size:2.5em">Scores</h1><p class="sub" style="font-size:1.2em">after question ' + s.q + ' of ' + s.n + '</p>') + '</div>' +
      '<div style="font-size:1.6em;max-width:30em;margin:auto">' + list(s.ph === 'done' ? top.slice(1) : top) + '</div>';
  }
  $('wrapTv').innerHTML = h;
  const c = $('tvqr');
  if (c) {
    const Q = qrOf(joinUrl());
    if (Q) {
      const n = Q.size, m = 8;
      c.width = c.height = n * m;
      const g = c.getContext('2d'); g.fillStyle = '#fff'; g.fillRect(0, 0, n * m, n * m); g.fillStyle = '#000';
      for (let y = 0; y < n; y++) for (let x = 0; x < n; x++) if (Q.dark(x, y)) g.fillRect(x * m, y * m, m, m);
    }
  }
}

function draw() {
  if (!ST) return;
  if (ROLE === 'play' && ME) drawPlay();
  else if (ROLE === 'host') drawHost();
  else if (ROLE === 'tv') drawTv();
}
poll();
