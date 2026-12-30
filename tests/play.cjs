// node tests/play.cjs outprefix "Module Name" step step ...   steps: ms number, key name, 't:text', 's' (screenshot), 'c:serial command', 'tag:N', 'log'
const { boot } = require('./harness.cjs');
(async () => { const [out, mod, ...steps] = process.argv.slice(2); const s = await boot(); await s.run(9000); s.log.length = 0; s.events.length = 0; let n = 0; const w0 = Date.now();
  const shot = () => s.shot(`${out}-${n++}.rgba`);
  try { for (const x of steps) if (x.startsWith('tag:')) s.M._sim_tag(+x.slice(4)); await s.serial('run ' + mod, 2500); for (const x of steps) { if (/^\d+$/.test(x)) await s.run(+x); else if (x === 's') shot(); else if (x.startsWith('t:')) await s.type(x.slice(2)); else if (x.startsWith('c:')) await s.serial(x.slice(2)); else if (x.startsWith('k:')) await s.key(x.slice(2)); else if (x === 'log') console.log(s.log.join('').slice(-1500)); else if (x === 'ev') console.log(s.events.filter(e => !['module', 'hidmouse', 'led'].includes(e[0])).slice(-14).map(e => e.join(': ')).join('\n')); else if (!x.startsWith('tag:')) await s.key(x); } }
  catch (e) { shot(); console.log(mod, 'CRASH', String(e.stack).slice(0, 600)); }
  if (Date.now() - w0 > 8000 || s.dead) console.log(mod, 'ms', Date.now() - w0, s.dead); process.exit(); })();
