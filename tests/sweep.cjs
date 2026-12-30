// Runs every menu entry in its own fresh boot. node tests/sweep.cjs outdir [filter] ; writes NNN-name-{1,2,3}.rgba + report.json
const { boot } = require('./harness.cjs'), fs = require('fs'), path = require('path'), { fork } = require('child_process');
const JOBS = 4, out = process.argv[2], filter = process.argv[3] || '';
async function one(i, name) {
  const s = await boot(); await s.run(9000); const w0 = Date.now(); s.log.length = 0; const r = { i, name }, f = n => path.join(out, `${String(i).padStart(3, '0')}-${name.replace(/[^\w]+/g, '_')}-${n}.rgba`);
  try {
    await s.serial('run ' + i, 2500); s.shot(f(1)); r.h1 = s.hash(); await s.run(9000); s.shot(f(2)); r.h2 = s.hash();
    if (!s.dead) { await s.key('ok'); await s.run(9000); s.shot(f(3)); r.h3 = s.hash(); }
    r.launched = s.log.some(l => l.includes('[KERN] launch')); s.M.ccall('sim_serial', null, ['string'], ['home\n']); await s.run(3000);
    r.log = s.log.join('').slice(-700); r.leak = (r.log.match(/\[LEAK\].*/) || [])[0];
  } catch (e) { r.crash = String(e.stack || e).slice(0, 1500); }
  r.dead = s.dead; r.slow = s.slow; r.ms = Date.now() - w0; r.ev = [...new Set(s.events.map(e => e[0]))].join(','); return r;
}
if (process.send) process.on('message', async m => { if (!m) process.exit(0); process.send(await one(m[0], m[1]).catch(e => ({ i: m[0], name: m[1], crash: String(e.stack || e).slice(0, 1500) }))); });
else (async () => {
  fs.mkdirSync(out, { recursive: true }); const s = await boot(); await s.run(9000); s.log.length = 0; await s.serial('menudump', 1500);
  const list = s.log.join('').split('\n').map(l => l.match(/^MD (\d+)\t(.*)/)).filter(Boolean).map(m => [+m[1], m[2].trim()]).filter(m => m[1].toLowerCase().includes(filter.toLowerCase()) || filter.split(',').includes(String(m[0]))), res = [], total = list.length; let live = JOBS;
  const spawn = () => { const c = fork(__filename, [out]); let cur = null, tm; const next = () => { cur = list.shift(); clearTimeout(tm); if (!cur) { c.send(null); return; } tm = setTimeout(() => { res.push({ i: cur[0], name: cur[1], crash: 'TIMEOUT' }); cur = null; c.kill('SIGKILL'); }, 60000); c.send(cur); };
    c.on('message', r => { res.push(r); cur = null; next(); }); c.on('exit', () => { clearTimeout(tm); if (cur) res.push({ i: cur[0], name: cur[1], crash: 'worker died' }); if (list.length) spawn(); else if (!--live) done(); }); next(); };
  const done = () => { res.sort((a, b) => a.i - b.i); fs.writeFileSync(path.join(out, 'report.json'), JSON.stringify(res, null, 1)); const bad = res.filter(r => r.crash || r.dead || !r.launched); console.log(`${res.length}/${total} entries, ${bad.length} with a problem, slowest ${Math.max(...res.map(r => r.ms || 0))} ms`); for (const r of bad) console.log(r.i, r.name, '|', (r.crash || r.dead || 'not launched: ' + (r.log || '').slice(0, 120)).split('\n').slice(0, 4).join(' / ').slice(0, 300)); };
  for (let k = 0; k < JOBS; k++) spawn();
})();
