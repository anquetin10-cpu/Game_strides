// Jalon J5 (correction) : flaques de lumière des lampadaires du web vers Unreal. Ouvre scripts/unreal/lampes-export.html
// dans Chrome sans fenêtre (le World du jeu construit tel quel) et écrit unreal/StridesGrandTour/Content/Data/world_lamps.json
// (positions des flaques dans le repère du web, taille et dégradé de _buildLampPools). Ne modifie rien dans src/.
//
// Usage (serveur Vite sur BASE, défaut http://127.0.0.1:5178 ; Chrome installé, aucun téléchargement) :
//   node --import ./scripts/unreal/pw-chrome.mjs scripts/unreal/export-lampes.mjs [--check]
import { chromium } from 'playwright';
import { readFileSync, writeFileSync, existsSync } from 'node:fs';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';
import { execFileSync } from 'node:child_process';

const ROOT = join(dirname(fileURLToPath(import.meta.url)), '../..');
const BASE = process.env.BASE || 'http://127.0.0.1:5178';
const CHECK = process.argv.includes('--check');
const git = (...a) => execFileSync('git', a, { cwd: ROOT }).toString().trim();

const browser = await chromium.launch({ headless: true, args: ['--use-angle=swiftshader', '--enable-unsafe-swiftshader'] });
let R;
try {
  const page = await browser.newPage();
  page.on('pageerror', (e) => console.log('[page] erreur', e.message));
  await page.goto(`${BASE}/scripts/unreal/lampes-export.html`, { timeout: 180000 });
  await page.waitForFunction(() => window.__lampesReady === true, null, { timeout: 300000 });
  R = await page.evaluate(() => window.__lampes);
} finally {
  await browser.close();
}
const r4 = (v) => Math.round(v * 1e4) / 1e4;
const data = {
  schema: 'strides.world_lamps/1',
  generator: 'scripts/unreal/export-lampes.mjs (page scripts/unreal/lampes-export.html)',
  source: ['src/world/world.js (lamp, _buildLampPools, update : opacité = night, visibles si night > 0,05)'],
  srcTree: git('rev-parse', 'HEAD:src'),
  size: R.size,
  gradient: R.gradient,
  pools: R.pools.map((p) => p.map(r4)),
};
const file = join(ROOT, 'unreal/StridesGrandTour/Content/Data/world_lamps.json');
const text = JSON.stringify(data) + '\n';
const same = existsSync(file) && readFileSync(file, 'utf8') === text;
if (CHECK) {
  console.log(`${file} : ${same ? 'identique' : 'DIFFÉRENT'} de l’export du jeu`);
  process.exit(same ? 0 : 1);
}
if (!same) writeFileSync(file, text);
console.log(`${data.pools.length} flaques de lumière${same ? ' (inchangé)' : ' écrites'} : ${file}`);
