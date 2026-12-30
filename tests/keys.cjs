// Prints the keys lit for every menu entry, on its first screen: node tests/keys.cjs [filter] [keys to press first, comma separated]
const { boot } = require('./harness.cjs'), { fork } = require('child_process'), JOBS = 4;
const show = t => t.split(' ').filter(Boolean).map(x => ({ 59: 'up', 46: 'down', 44: 'left', 47: 'right', 10: 'ok', 96: 'esc', 8: 'del', 9: 'tab', 32: 'space' })[x] || (+x ? String.fromCharCode(x) : x)).join(' ');
async function one(i, name, press) { const s = await boot(); await s.run(5000); const first = i < 0 ? '' : (await s.serial('run ' + i, 200), ''); await s.run(9000); const cur = () => show((s.events.filter(e => e[0] === 'keys').pop() || [0, ''])[1]); let o = [cur()]; for (const k of press) { await (k.length > 1 ? s.key(k) : s.type(k)); await s.run(1500); o.push(k + ' -> ' + cur()); } return first + o.join('  |  '); }
if (process.send) process.on('message', async m => { if (!m) process.exit(0); process.send([m[0], m[1], await one(...m).catch(e => 'ERROR ' + (e.stack || e))]); });
else (async () => {
  const f = (process.argv[2] || '').toLowerCase(), press = (process.argv[3] || '').split(',').filter(Boolean), s = await boot(); await s.run(5000); s.log.length = 0; await s.serial('menudump', 1500);
  const list = s.log.join('').split('\n').map(l => l.match(/^MD (\d+)\t(.*)/)).filter(Boolean).map(m => [+m[1], m[2].trim(), press]).filter(m => m[1].toLowerCase().includes(f)); if (!f) list.unshift([-1, 'Main menu', press]); const res = []; let live = Math.min(JOBS, list.length);
  for (let k = live; k--;) { const c = fork(__filename); const next = () => { c.send(list.shift() || null); }; c.on('message', r => { res.push(r); next(); }); c.on('exit', () => { if (!--live) for (const r of res.sort((a, b) => a[0] - b[0])) console.log(String(r[0]).padStart(3), r[1].padEnd(26), r[2]); }); next(); }
})();
