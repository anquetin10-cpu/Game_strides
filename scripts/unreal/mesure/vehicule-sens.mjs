// Lot M4 (mesure, sans correction) : P1 « voiture qui avance seule après un passage en R ».
// Rejoue la VRAIE TruckSim du jeu web (src/entities/truckPhysics.js, non modifié) sur des séquences de commandes
// scriptées au pas du jeu (1/30 s) et sur un balayage « vitesse de sens contraire au rapport engagé, aucune touche ».
// Sortie : unreal/core/tests/oracles/vehicule_sens.json (oracle du ctest « vehicules_sens »).
// Usage : node scripts/unreal/mesure/vehicule-sens.mjs [--write | --check] [--quiet]
//   sans option : affiche le relevé ; --write : écrit l'oracle ; --check : échoue si l'oracle versionné diffère.
import { readFileSync, writeFileSync, existsSync } from 'node:fs';
import { join, dirname } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
const ROOT = join(dirname(fileURLToPath(import.meta.url)), '../../..');
const { TruckSim, VEHICLE_SPECS } = await import(pathToFileURL(join(ROOT, 'src/entities/truckPhysics.js')).href);
const OUT = join(ROOT, 'unreal/core/tests/oracles/vehicule_sens.json');
const WRITE = process.argv.includes('--write'), CHECK = process.argv.includes('--check'), QUIET = process.argv.includes('--quiet') || WRITE || CHECK;
const KIND = 'p3008';
const DT = 1 / 30;
const r6 = (v) => Math.round(v * 1e6) / 1e6;
// Séquences : [durée s, gaz (-1..1), choc] ; choc = coefficient de impact() appliqué au début du segment
// (vehicle.js:368 : impact(-0.25) quand une collision du monde dépasse 2,5 m/s ; StridesVehicle.cpp le reprend).
const SEQ = {
  'R-choc-puis-rien': [[1, 0], [6, -1], [1 / 30, 0, -0.25], [20, 0]],
  'D-choc-puis-rien': [[1, 0], [6, 1], [1 / 30, 0, -0.25], [20, 0]],
  'R-puis-rien': [[1, 0], [6, -1], [20, 0]],
  'D-puis-rien': [[1, 0], [6, 1], [20, 0]],
  'D-frein-R-W': [[1, 0], [6, 1], [8, -1], [1, 0], [4, 1], [10, 0]],
};
const fresh = () => { const s = new TruckSim(VEHICLE_SPECS[KIND]); s.engineOn = true; return s; };
const runs = {};
for (const [name, seq] of Object.entries(SEQ)) {
  const s = fresh();
  const rows = [];
  let n = 0, vmax = 0;
  for (const [dur, thr, k] of seq) {
    if (k !== undefined) s.impact(k);
    const steps = Math.round(dur / DT);
    for (let i = 0; i < steps; i++) {
      s.step(DT, { throttle: thr, steer: 0 });
      vmax = Math.max(vmax, Math.abs(s.vx));
      if (++n % 3 === 0) rows.push([r6(n * DT), thr, r6(s.vx), s.gear, r6(s.rpm)]);
    }
  }
  runs[name] = { seq, frames: n, final: { vx: r6(s.vx), gear: s.gear, label: s.gearLabel }, vmaxKmh: r6(vmax * 3.6), rows };
}
// Balayage : rapport posé (R, ou D de départ), vitesse initiale de sens contraire, aucune touche pendant 30 s.
const sweep = [];
for (const g of [-1, 1]) {
  for (const v0 of [1, 2, 3, 4, 6, 8, 12]) {
    const s = fresh();
    s.gear = s.shiftTo = g < 0 ? -1 : s.spec.startGear;
    s.shiftT = 0;
    s.vx = g < 0 ? v0 : -v0;
    let vmax = Math.abs(s.vx), v5 = 0;
    for (let i = 0; i < 900; i++) {
      s.step(DT, { throttle: 0, steer: 0 });
      vmax = Math.max(vmax, Math.abs(s.vx));
      if (i === 149) v5 = s.vx;
    }
    sweep.push({ gear: g, v0: g < 0 ? v0 : -v0, v5: r6(v5), v30: r6(s.vx), vmaxKmh: r6(vmax * 3.6), label: s.gearLabel });
  }
}
const doc = { source: 'src/entities/truckPhysics.js (TruckSim du web, non modifié)', kind: KIND, dt: r6(DT), runs, sweep };
const text = JSON.stringify(doc) + '\n';
if (WRITE) writeFileSync(OUT, text);
if (CHECK) {
  if (!existsSync(OUT) || readFileSync(OUT, 'utf8') !== text) { console.error(`vehicule_sens.json : écart avec le jeu web (relancer avec --write)`); process.exit(1); }
}
if (!QUIET) {
  for (const [name, r] of Object.entries(runs)) console.log(`${name} : fin vx=${r.final.vx.toFixed(2)} m/s (${(r.final.vx * 3.6).toFixed(1)} km/h), rapport ${r.final.label}, max ${r.vmaxKmh.toFixed(1)} km/h`);
  for (const w of sweep) console.log(`balayage ${w.gear < 0 ? 'R, roule vers l\'avant' : 'D, roule vers l\'arrière'} ${Math.abs(w.v0)} m/s : à 5 s ${w.v5.toFixed(2)}, à 30 s ${w.v30.toFixed(2)} m/s, max ${w.vmaxKmh.toFixed(1)} km/h, ${w.label}`);
}
