// Rendert eine Szene von antvis (scene.json + scene.bin) mit three.js im Chromium zu PNG-Bildern.
// Das Material ist eine Nachbildung des Unreal-Materials M_AmeisePanzer (Masken in den Ecken-Farben,
// Instanz-Daten wie PerInstanceCustomData). Aufruf: node web/render.mjs OUTDIR [nurAnsicht] [Makro-Unschärfe 0..3]
import http from 'node:http';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { createRequire } from 'node:module';
const { chromium } = createRequire(import.meta.url)('playwright'); // vorinstalliert (global)

const here = path.dirname(fileURLToPath(import.meta.url));
const outDir = path.resolve(process.argv[2] || 'out/studio');
const only = process.argv[3] || '';
const makro = Number(process.argv[4] || 0);

const server = http.createServer((req, res) => {
  const url = decodeURIComponent(req.url.split('?')[0]);
  if (url === '/material.json') {
    // Material-Rechnungen von Unreal lesen (HLSL) und nach GLSL übersetzen, damit es nur eine Fassung gibt
    const py = fs.readFileSync(path.join(here, '../../../Unreal/AntsEverywhere/Content/Python/ae_materialien_ameisen.py'), 'utf8');
    const raw = n => py.split('\n' + n + ' = r"""')[1].split('"""')[0];
    const get = n => raw(n).replace('\nRAUSCHEN\n', '\n' + raw('RAUSCHEN')).replace('\nRELIEF\n', '\n' + raw('RELIEF'))
      .replace(/\bfloat([234])\b/g, 'vec$1').replace(/\blerp\b/g, 'mix').replace(/\bfrac\b/g, 'fract').replace(/\bsaturate\(/g, 'saturate(')
      .replace(/\bddx\b/g, 'dFdx').replace(/\bddy\b/g, 'dFdy').replace(/return (\w+);\s*$/, 'outC = $1;');
    res.writeHead(200, { 'Content-Type': 'application/json' });
    res.end(JSON.stringify({ cuticle: get('CUTICLE_HLSL'), brood: get('BROOD_HLSL'), wing: get('WING_HLSL'), crumb: get('KRUEMEL_HLSL'), fern: process.env.ANTVIS_FERN === '0' ? '' : get('FERN_BEINE_HLSL').replace('return ', 'outC = '), glanz: get('FERN_GLANZ_HLSL') }));
    return;
  }
  let file;
  if (url.startsWith('/three/')) file = path.join(here, 'node_modules/three', url.slice(7));
  else if (url.startsWith('/scene/')) file = path.join(outDir, url.slice(7));
  else file = path.join(here, url === '/' ? 'page.html' : url.slice(1));
  fs.readFile(file, (err, data) => {
    if (err) { res.writeHead(404); res.end(); return; }
    const type = file.endsWith('.js') || file.endsWith('.mjs') ? 'text/javascript' : file.endsWith('.html') ? 'text/html' : 'application/octet-stream';
    res.writeHead(200, { 'Content-Type': type });
    res.end(data);
  });
});
await new Promise(r => server.listen(0, '127.0.0.1', r));
const port = server.address().port;

const browser = await chromium.launch({ args: ['--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist'] });
const page = await browser.newPage();
page.on('console', m => { if (m.type() === 'error' || m.text().startsWith('[antvis]')) console.log(m.text()); });
page.on('pageerror', e => console.log('Seitenfehler:', e.message));
await page.goto(`http://127.0.0.1:${port}/?makro=${makro}&licht=${process.env.ANTVIS_LICHT || ''}`);
await page.waitForFunction(() => window.antvisReady === true || window.antvisError, null, { timeout: 120000 });
const err = await page.evaluate(() => window.antvisError);
if (err) { console.log('Fehler:', err); process.exit(1); }
const views = await page.evaluate(() => window.antvisViews());
for (const v of views) {
  if (only && v !== only) continue;
  const t0 = Date.now();
  const data = await page.evaluate(name => window.antvisRender(name), v);
  const png = Buffer.from(data.split(',')[1], 'base64');
  const file = path.join(outDir, v + (makro ? '_makro' : '') + '.png');
  fs.writeFileSync(file, png);
  console.log(`${file} (${((Date.now() - t0) / 1000).toFixed(1)} s)`);
}
await browser.close();
server.close();
