// Headless driver: boots the firmware in Node, fast-forwards the virtual clock, takes screenshots.
const fs = require('fs'), path = require('path'); const web = process.env.SIM_WEB || path.join(__dirname, '..', 'web');
const KEYS = ['`1234567890-=\b', '\tqwertyuiop[]\\', '\x01\x02asdfghjkl;\'\n', '\x03\x04\x05zxcvbnm,./ '];
const SH = '~!@#$%^&*()_+\0\0QWERTYUIOP{}|\0\0ASDFGHJKL:"\0\0\0\0ZXCVBNM<>? ';
async function boot(opt = {}) {
  const log = [], events = []; const M = await require(path.join(web, 'evil.js'))({ locateFile: f => path.join(web, f), onSimSerial: s => { log.push(s); if (opt.verbose) process.stdout.write(s); }, onSimEvent: (k, t) => { events.push([k, t]); }, print: s => console.log(s), printErr: s => { log.push('ERR ' + s); console.error('ERR', s); } });
  const b = fs.readFileSync(path.join(web, 'sd.bin')), n = b.readUInt32LE(0), idx = JSON.parse(b.subarray(4, 4 + n)); let o = 4 + n; const made = new Set();
  for (const [p, sz] of idx) { const d = path.dirname(p); if (!made.has(d)) { M.FS.mkdirTree(d); made.add(d); } M.FS.writeFile(p, b.subarray(o, o + sz)); o += sz; }
  if (opt.files) for (const [p, c] of Object.entries(opt.files)) M.FS.writeFile(p, c);
  M._sim_start(); const s = { M, log, events, t: 0, pcm: 0, dead: null };
  s.run = async ms => { for (let e = s.t + ms; s.t < e; s.t += 16) { let r; const w0 = Date.now(); do r = M._sim_tick(r === 1 ? 0 : 16, 200); while (r === 1 && Date.now() - w0 < 4000); if (r === 1) s.slow = (s.slow || 0) + 1; if (r === 2) { s.dead = 'reboot'; return; } } };
  s.serial = async (c, ms = 200) => { M.ccall('sim_serial', null, ['string'], [c + '\n']); await s.run(ms); };
  s.press = async (r, c, ms = 60, after = 120) => { M._sim_key(r, c, 1); await s.run(ms); M._sim_key(r, c, 0); await s.run(after); };
  s.key = async (k, after) => { const nm = { up: ';', down: '.', left: ',', right: '/', ok: '\n', back: '`', del: '\b', tab: '\t', space: ' ' }; const c = nm[k] || k; let i = KEYS.findIndex(x => x.includes(c)); if (i >= 0) return s.press(i, KEYS[i].indexOf(c), 60, after); const j = SH.indexOf(c); if (j < 0) throw new Error('key ' + k); M._sim_key(2, 1, 1); await s.press(Math.floor(j / 14), j % 14, 60, after); M._sim_key(2, 1, 0); await s.run(40); };
  s.type = async t => { for (const c of t) await s.key(c, 60); };
  s.shot = f => { const p = M._sim_frame(); fs.writeFileSync(f, Buffer.from(M.HEAPU8.buffer, p, 240 * 135 * 4)); };
  s.hash = () => { const p = M._sim_frame() >> 2; let h = 0, c = new Set(); for (let i = 0; i < 32400; i++) { const v = M.HEAPU32[p + i]; h = (h * 31 + v) | 0; c.add(v); } return [h, c.size]; };
  return s;
}
module.exports = { boot };
