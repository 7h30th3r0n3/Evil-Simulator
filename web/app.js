'use strict';
const $ = id => document.getElementById(id), WIKI = 'https://github.com/7h30th3r0n3/Evil-M5Project/wiki/';
const KEYS = ['`1234567890-=\b', '\tqwertyuiop[]\\', '\x01\x02asdfghjkl;\'\n', '\x03\x04\x05zxcvbnm,./ '];
const SHIFTED = '~!@#$%^&*()_+\0\0QWERTYUIOP{}|\0\0ASDFGHJKL:"\0\0\0\0ZXCVBNM<>? ';
const NAMED = { ArrowUp: ';', ArrowDown: '.', ArrowLeft: ',', ArrowRight: '/', Enter: '\n', Escape: '`', Backspace: '\b', Delete: '\b', Tab: '\t' };
let sim = null, seq = 0, sound = true, carry = 0, last = 0, busy = false, wantRun = new URLSearchParams(location.search).get('run');
const ctx = $('screen').getContext('2d'), img = ctx.createImageData(240, 135);

// ---- audio ----
let ac = null, pcmAt = 0;
const audio = () => { if (!ac) ac = new (window.AudioContext || window.webkitAudioContext)(); if (ac.state === 'suspended') ac.resume(); return ac; };
function tone(hz, ms, vol) { if (!sound || !ac || ac.state !== 'running' || hz < 20) return; const o = ac.createOscillator(), g = ac.createGain(), t = ac.currentTime; o.type = 'square'; o.frequency.value = hz; g.gain.value = 0.08 * vol; o.connect(g).connect(ac.destination); o.start(t); o.stop(t + Math.min(ms || 200, 4000) / 1000); }
function pcm(d, rate, stereo, vol) { if (!sound || !ac || ac.state !== 'running') return; const ch = stereo ? 2 : 1, n = d.length / ch | 0; if (!n) return; const b = ac.createBuffer(ch, n, rate); for (let c = 0; c < ch; c++) { const o = b.getChannelData(c); for (let i = 0; i < n; i++) o[i] = d[i * ch + c] / 32768; } const s = ac.createBufferSource(), g = ac.createGain(); s.buffer = b; g.gain.value = 0.5 * vol; s.connect(g).connect(ac.destination); pcmAt = Math.max(pcmAt, ac.currentTime + 0.03); s.start(pcmAt); pcmAt += b.duration; }

// ---- panels ----
const clock = () => new Date().toTimeString().slice(0, 8);
let lastFeed = '';
function feed(t) { if (!t || t === lastFeed) return; lastFeed = t; const li = document.createElement('li'), tm = document.createElement('time'); tm.textContent = clock(); li.append(tm, t); $('feed').prepend(li); while ($('feed').children.length > 200) $('feed').lastChild.remove(); }
let termBuf = '';
function term(s) { termBuf = (termBuf + s).slice(-30000); const t = $('term'), end = t.scrollHeight - t.scrollTop - t.clientHeight < 40; t.textContent = termBuf; if (end) t.scrollTop = t.scrollHeight; }
const HID = { 0x80: 'Ctrl', 0x81: 'Shift', 0x82: 'Alt', 0x83: 'Win', 0x84: 'Ctrl', 0x85: 'Shift', 0x86: 'AltGr', 0x87: 'Win', 0xB0: 'Enter', 0xB1: 'Esc', 0xB2: 'Backspace', 0xB3: 'Tab', 0xD4: 'Delete', 0xDA: 'Up', 0xD9: 'Down', 0xD8: 'Left', 0xD7: 'Right', 0xC1: 'CapsLock', 0xED: 'Menu' }; for (let i = 0; i < 12; i++) HID[0xC2 + i] = 'F' + (i + 1);
let held = new Set(), typed = '';
function hid(k, down) {
  if (k < 0) { held.clear(); return; } if (!down) { held.delete(k); return; }
  if (k >= 0x80 && k <= 0x87 && down === 1) { held.add(k); return; }
  const mods = [...held].filter(m => m !== 0x81 && m !== 0x85).map(m => HID[m]), ch = HID[k] || String.fromCharCode(k);
  if (mods.length) typed += '\n[' + [...mods, ch].join(' + ') + ']\n'; else if (k === 0xB0 || k === 10) typed += '\n'; else if (k === 0xB2 || k === 8) typed = typed.slice(0, -1); else if (HID[k]) typed += '[' + ch + ']'; else typed += ch;
  typed = typed.slice(-12000); $('typed').textContent = typed; $('typed').scrollTop = 1e9;
}
let mx = 50, my = 60; function mouse(x, y) { mx = Math.min(94, Math.max(2, mx + x / 4)); my = Math.min(92, Math.max(2, my + y / 4)); $('cursor').style.left = mx + '%'; $('cursor').style.top = my + '%'; }
const TEXT = {
  wifi: t => t ? 'The device joined ' + t : 'The device left the WiFi network', ap: t => t ? 'New access point on the air: ' + t : 'The access point went off', beacon: t => 'Phones now list the network "' + t + '"', deauth: () => 'Deauthentication frames on the air, clients drop and reconnect', bleadv: t => t ? 'Bluetooth advertisement: ' + t : '', blepeer: t => t, ledstrip: t => 'LED strip: ' + t, usb: t => t === 'ncm' ? 'The PC found a new USB network adapter' : 'The PC found a new USB device', reboot: () => 'The device restarts', sleep: () => 'The device sleeps, press a key', victim: t => t, lan: t => t };
function setModule(n) { $('nowname').textContent = n || 'Main menu'; const p = n && (window.WIKI_PAGES[n] || null); $('nowwiki').href = WIKI + (p || ''); $('nowwiki').textContent = p ? 'Wiki page for this feature' : 'Open the wiki'; for (const b of $('list').querySelectorAll('button')) b.classList.toggle('cur', b.textContent === n); }
// Light the keys the firmware is listening to on this screen (list built by src/keys.cpp).
function showKeys(t) {
  const w = new Set(t.split(' ').filter(Boolean)), text = w.has('text'), any = w.has('any');
  btn.forEach((b, i) => {
    const r = i / 14 | 0, c = i % 14, ch = KEYS[r][c], alt = SHIFTED[i], n = ch.charCodeAt(0), plain = w.has(String(n)), shifted = alt > ' ' && !/[A-Z]/.test(alt) && w.has(String(alt.charCodeAt(0)));
    b.classList.toggle('use', plain || shifted || ch === '\x01' && w.has('fn') || ch === '\x03' && w.has('ctrl')); b.classList.toggle('type', any && !(r > 1 && c < 2 || r === 3 && c < 3) || text && n >= 32 && ch !== '`');
  });
}
function onEvent(k, t) {
  if (k === 'keys') return showKeys(t);
  if (k === 'module') return setModule(t); if (k === 'hidkey') { const [c, d] = t.split(',').map(Number); return hid(c, d); } if (k === 'hidmouse') { const [x, y] = t.split(',').map(Number); return mouse(x, y); }
  if (k === 'led') { const [r, g, b] = t.split(',').map(Number), on = r + g + b; $('led').style.background = on ? `rgb(${r * 4},${g * 4},${b * 4})` : 'none'; $('led').style.boxShadow = on ? `0 0 24px 8px rgb(${r * 4},${g * 4},${b * 4})` : 'none'; return; }
  if (TEXT[k]) feed(TEXT[k](t));
}

// ---- firmware ----
let sdImage = null, menuLog = null;
function mkdirs(FS, p, made) { const d = p.slice(0, p.lastIndexOf('/')); if (!made.has(d)) { FS.mkdirTree(d); made.add(d); } }
async function start(files) {
  const mine = ++seq; sim = null; setModule(''); showKeys('');
  const M = await EvilSim({ onSimSerial: s => { if (mine !== seq) return; if (menuLog !== null) menuLog += s; else term(s); }, onSimEvent: (k, t) => mine === seq && onEvent(k, t), onSimTone: tone, onSimPcm: pcm, print() {}, printErr: s => console.warn(s) });
  const made = new Set();
  if (files) for (const [p, d] of files) { mkdirs(M.FS, p, made); M.FS.writeFile(p, d); }
  else { const v = new DataView(sdImage), n = v.getUint32(0, true), idx = JSON.parse(new TextDecoder().decode(new Uint8Array(sdImage, 4, n))); let o = 4 + n; for (const [p, sz] of idx) { mkdirs(M.FS, p, made); M.FS.writeFile(p, new Uint8Array(sdImage, o, sz)); o += sz; } }
  if (mine !== seq) return; M._sim_seed && M._sim_seed(Math.random() * 1e9 | 0); M._sim_start(); sim = M; putTag(); carry = 0; last = performance.now(); $('boot').hidden = true;
}
function sdFiles(M) { const out = [], walk = d => { for (const n of M.FS.readdir(d)) { if (n === '.' || n === '..') continue; const p = d + '/' + n, st = M.FS.stat(p); if (M.FS.isDir(st.mode)) walk(p); else out.push([p, M.FS.readFile(p)]); } }; walk('/sd'); return out; }
const serial = s => sim && sim.ccall('sim_serial', null, ['string'], [s + '\n']);
let ticks = 0, menuAsked = false;
function frame(now) {
  requestAnimationFrame(frame); if (!sim) return; const M = sim; let dt = Math.min(now - last, 100); last = now;
  let r; try { r = M._sim_tick(busy ? 0 : Math.max(1, Math.round(dt)), 14); } catch (e) { console.error(e); sim = null; feed('The simulator crashed, restarting it'); start(sdFiles(M)); return; }
  busy = r === 1; if (r === 2) { const f = sdFiles(M); start(f); return; }
  const p = M._sim_frame(); img.data.set(M.HEAPU8.subarray(p, p + 129600)); ctx.putImageData(img, 0, 0);
  if (!menuAsked && ++ticks % 30 === 0 && termBuf.includes('boot ok')) { menuAsked = true; menuLog = ''; serial('menudump'); const w = setInterval(() => { if (!menuLog.includes('MD_END')) return; clearInterval(w); const l = menuLog; menuLog = null; fillMenu(l); }, 100); }
}
function fillMenu(l) {
  const names = [...l.matchAll(/^MD (\d+)\t(.*)$/gm)].map(m => m[2].trim());
  for (const n of names) { const li = document.createElement('li'), b = document.createElement('button'); b.type = 'button'; b.textContent = n; b.onclick = () => open(n); li.append(b); $('list').append(li); }
  const w = wantRun && names.find(n => n.toLowerCase() === wantRun.toLowerCase()); wantRun = null; if (w) open(w);
}
let opening = 0;
function open(n) { const o = ++opening; const inMenu = $('nowname').textContent === 'Main menu'; if (!inMenu) serial('home'); let tries = 0; const go = () => { if (o !== opening) return; if ($('nowname').textContent === 'Main menu') serial('run ' + n); else if (++tries < 80) setTimeout(go, 100); }; setTimeout(go, inMenu ? 0 : 300); }

// ---- keys: centres measured on the photo ----
const CX = [124, 236, 347, 459, 570, 681, 792, 904, 1015, 1127, 1238, 1352, 1465, 1577], CY = [855, 999, 1143, 1287], NAMES = { '`': 'esc', '\b': 'del', '\t': 'tab', '\n': 'ok', '\x01': 'fn', '\x02': 'shift', '\x03': 'ctrl', '\x04': 'opt', '\x05': 'alt', ' ': 'space' }, btn = [];
const sticky = new Set();
function key(r, c, down) { if (!sim) return; sim._sim_key(r, c, down ? 1 : 0); btn[r * 14 + c].classList.toggle('on', !!down); }
for (let r = 0; r < 4; r++) for (let c = 0; c < 14; c++) {
  const b = document.createElement('button'); b.type = 'button'; b.tabIndex = -1; const x = CX[c] + (c > 10 ? r * 1.5 : 0); b.style.left = (x - 24) / 16.52 + '%'; b.style.top = (CY[r] - 310 + 30) / 10.76 - 12.4 + '%'; b.setAttribute('aria-label', NAMES[KEYS[r][c]] || KEYS[r][c]); btn.push(b); $('keys').append(b);
  const mod = (r === 2 && c < 2) || (r === 3 && c < 3); let down = false;
  b.addEventListener('pointerdown', e => { e.preventDefault(); audio(); if (mod) { const id = r * 14 + c; if (sticky.delete(id)) key(r, c, 0); else { sticky.add(id); key(r, c, 1); } return; } down = true; b.setPointerCapture(e.pointerId); key(r, c, 1); });
  const up = () => { if (!down) return; down = false; setTimeout(() => { key(r, c, 0); for (const id of sticky) key(id / 14 | 0, id % 14, 0); sticky.clear(); }, 50); }; b.addEventListener('pointerup', up); b.addEventListener('pointercancel', up);
}
const pressed = new Map();
addEventListener('keydown', e => {
  if (e.target.matches('input') || e.ctrlKey || e.metaKey || e.altKey && !e.getModifierState('AltGraph')) return; const ch = NAMED[e.key] || (e.key.length === 1 ? e.key : null); if (!ch) return;
  let r = KEYS.findIndex(k => k.includes(ch)), c, sh = false; if (r >= 0) c = KEYS[r].indexOf(ch); else { const j = SHIFTED.indexOf(ch); if (j < 0) return; r = j / 14 | 0; c = j % 14; sh = true; }
  e.preventDefault(); audio(); if (pressed.has(e.code)) return; pressed.set(e.code, [r, c, sh, performance.now()]); if (sh) key(2, 1, 1); key(r, c, 1);
});
const release = code => { const p = pressed.get(code); if (!p) return; pressed.delete(code); setTimeout(() => { key(p[0], p[1], 0); if (p[2]) key(2, 1, 0); }, Math.max(0, 50 - (performance.now() - p[3]))); };
addEventListener('keyup', e => release(e.code)); addEventListener('blur', () => { for (const c of [...pressed.keys()]) release(c); });

const putTag = () => sim && sim._sim_tag(+$('tag').value); $('tag').onchange = putTag;
$('screen').onclick = () => $('device').classList.toggle('big');
for (const b of $('tabs').children) b.onclick = () => { for (const x of $('tabs').children) { x.setAttribute('aria-selected', x === b); $('p-' + x.dataset.t).hidden = x !== b; } };
$('find').oninput = () => { const q = $('find').value.toLowerCase(); for (const li of $('list').children) li.hidden = !li.textContent.toLowerCase().includes(q); };
$('sform').onsubmit = e => { e.preventDefault(); term('> ' + $('sline').value + '\n'); serial($('sline').value); $('sline').value = ''; };
$('sound').onclick = () => { sound = !sound; audio(); $('sound').textContent = sound ? 'Sound on' : 'Sound off'; $('sound').setAttribute('aria-pressed', sound); };
$('reset').onclick = () => { typed = ''; $('typed').textContent = ''; start(null); };
(async () => { try { const r = await fetch('sd.bin'); if (!r.ok) throw new Error('sd.bin ' + r.status); sdImage = await r.arrayBuffer(); await start(null); requestAnimationFrame(frame); } catch (e) { console.error(e); $('bootmsg').textContent = 'Could not load the firmware. ' + e.message; } })();
