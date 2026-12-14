// Confere o motor C++ (Source/Squig.cpp) contra o JavaScript original do MadCatEQ.
// Uso: node squig_compare.js <MadCatEQ.html> <targets.json> <saida_dir>
// Gera casos (FR, target, normalização, restrições) e os resultados do JS em <saida_dir>.
const fs = require('fs');
const [,, htmlPath, tgPath, outDir] = process.argv;
const html = fs.readFileSync(htmlPath, 'utf8');
const eng = html.slice(html.indexOf('<script id="eng">') + 17);
const src = eng.slice(0, eng.indexOf('</script>'));
const M = new Function(src + '\nreturn {Equalizer, f_values, smooth, find_offset, get sl(){return smooth_level}, set sl(v){smooth_level=v}, set sp(v){smooth_param=v}};')();
const T = JSON.parse(fs.readFileSync(tgPath, 'utf8'));
const onGrid = v => M.f_values.map((f, i) => [f, v[i]]);
function smoothAt(y, lv) { if (!lv) return y.slice(); M.sl = lv; M.sp = undefined; const r = M.smooth(y, null); M.sl = 5; M.sp = undefined; return r; }
function off(sm, nv) { if (nv.m !== 'hz') return M.find_offset(sm, nv.db); let i = 0; while (i < sm.length - 1 && sm[i][0] <= nv.hz) i++; return 60 - sm[i][1]; }
function norm(v, nv) { const s = smoothAt(v, nv.sm); const sm = M.f_values.map((f, i) => [f, s[i]]); const o = off(sm, nv); return { s, o, d: onGrid(v).map(([f, x]) => [f, x + o]) }; }
const cases = [
  { fr: 10, tg: 40, n: 5, nv: { m: 'db', db: 60, hz: 800, sm: 5 }, cfg: { f: [20, 15000], g: [-12, 12], q: [0.5, 2], t: [1, 1, 1] } },
  { fr: 3, tg: 70, n: 8, nv: { m: 'hz', db: 60, hz: 1000, sm: 10 }, cfg: { f: [20, 15000], g: [-12, 12], q: [0.5, 2], t: [1, 0, 0] } },
  { fr: 55, tg: 90, n: 10, nv: { m: 'db', db: 60, hz: 500, sm: 5 }, cfg: { f: [20, 20000], g: [-40, 40], q: [0.1, 10], t: [1, 1, 1] } },
  { fr: 80, tg: 12, n: 3, nv: { m: 'hz', db: 60, hz: 500, sm: 0 }, cfg: { f: [100, 8000], g: [-6, 6], q: [0.5, 5], t: [1, 1, 0] } },
];
fs.mkdirSync(outDir, { recursive: true });
cases.forEach((c, k) => {
  const fr = norm(T[c.fr].v, c.nv), tg = norm(T[c.tg].v, c.nv);
  Object.assign(M.Equalizer.config, { AutoEQRange: c.cfg.f, OptimizeGainRange: c.cfg.g, OptimizeQRange: c.cfg.q, EqMaxBands: 0, EqAllowedTypes: { PK: !!c.cfg.t[0], LSQ: !!c.cfg.t[1], HSQ: !!c.cfg.t[2] } });
  const t0 = Date.now();
  const fl = M.Equalizer.autoeq(fr.d, tg.d, c.n);
  const pre = M.Equalizer.calc_preamp(fr.d, M.Equalizer.apply(fr.d, fl));
  const geq = M.Equalizer.as_graphic_eq(fl);
  const inp = [T[c.fr].v.join(' '), T[c.tg].v.join(' '), [c.n, c.nv.m === 'hz' ? 1 : 0, c.nv.db, c.nv.hz, c.nv.sm, ...c.cfg.f, ...c.cfg.g, ...c.cfg.q, ...c.cfg.t].join(' ')].join('\n');
  fs.writeFileSync(`${outDir}/case${k}.in`, inp + '\n');
  const out = [`offsets ${fr.o} ${tg.o}`, `smooth ${fr.s.join(' ')}`, `preamp ${pre}`, ...fl.map(f => `filter ${f.type} ${f.freq} ${f.q} ${f.gain}`), `geq ${geq.map(p => p[1]).join(' ')}`].join('\n');
  fs.writeFileSync(`${outDir}/case${k}.js.out`, out + '\n');
  console.log(`caso ${k}: ${fl.length} filtros em ${Date.now() - t0} ms (JS)`);
});
