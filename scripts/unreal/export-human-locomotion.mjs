#!/usr/bin/env node
// Oracle de la marche à pied (étape A, animations du personnage) : src/entities/human/anim.js INCHANGÉ (importé tel
// quel, avec skeleton.js et three), pose « walk » (animateHuman → locomotion, lockFoot, plantFoot, lissage), rejoué hors
// navigateur sur des trajectoires fixes, avec le squelette de 25 os aux proportions d'un rig donné
// (unreal/core/tests/oracles/monte/rigs/<rig>.json). Le déplacement du personnage reprend human.js move() et update()
// (accélération 14 / 18 m/s², cap amorti dampAngle 12, turnRate filtré 0,6 / 0,4, st.world = position, cap, échelle 1).
//
// Hasard : Math.random est remplacé par mulberry32(graine) pendant le rejeu (même générateur que
// StridesCore/HumanLocomotion : mulberry32Next), ce qui rend la comparaison exacte.
// heelBack : null dans le rig rider_f (champ sexué de rigInfo) ; on prend celui de skeleton.js rigInfo('f') (0,055),
// écrit dans chaque scénario et dans Content/Data/human_walk.json, lu par le jeu.
//
// Usage (racine du dépôt) : node scripts/unreal/export-human-locomotion.mjs [--check]
//   --check : n'écrit rien, sort en code 1 si un fichier versionné diffère de l'export.
// Sorties : unreal/core/tests/oracles/marche/<rig>-<scénario>.json, index.json ; Content/Data/human_walk.json.
// Mesures de référence du web (opposition bras / jambes, poses figées, glissement des pieds posés) : marche/mesures.json.
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import * as THREE from 'three';
import { animateHuman } from '../../src/entities/human/anim.js';
import { BONES, parentOf, rigInfo } from '../../src/entities/human/skeleton.js';
import { dampAngle, wrapAngle } from '../../src/core/math.js';

const ROOT = join(dirname(fileURLToPath(import.meta.url)), '../..');
const CHECK = process.argv.includes('--check');
const OUT = join(ROOT, 'unreal/core/tests/oracles/marche');
const DATA = join(ROOT, 'unreal/StridesGrandTour/Content/Data/human_walk.json');
const RIGS_DIR = join(ROOT, 'unreal/core/tests/oracles/monte/rigs');
const SCHEMA = 'strides.oracle.human_walk/1';
const EVERY = 4; // une image sur quatre est enregistrée (toutes sont rejouées)
let diffs = 0;

function emit(file, text) {
  const same = existsSync(file) && readFileSync(file, 'utf8') === text;
  if (CHECK) {
    if (!same) {
      console.error(`diffère : ${file}`);
      diffs++;
    }
    return;
  }
  if (same) return;
  mkdirSync(dirname(file), { recursive: true });
  writeFileSync(file, text);
}

function mulberry32(seed) {
  let a = seed >>> 0;
  return function () {
    a |= 0;
    a = (a + 0x6d2b79f5) | 0;
    let t = Math.imul(a ^ (a >>> 15), 1 | a);
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}

const HEEL_BACK = rigInfo('f').heelBack;

function skeleton(rig) {
  const group = new THREE.Group();
  group.scale.setScalar(rig.scale);
  const B = {};
  for (const n of BONES) {
    const b = new THREE.Bone();
    b.name = n;
    b.position.fromArray(rig.rest[n]);
    b.userData.rest = b.position.clone();
    B[n] = b;
    const p = parentOf(n);
    (p ? B[p] : group).add(b);
  }
  const info = { ...rig.info, heelBack: rig.info.heelBack ?? HEEL_BACK };
  Object.defineProperty(B, '__rig', { value: { info }, enumerable: false });
  return { group, B, info };
}

// Trajectoires : [durée (s), vitesse visée (m/s), cap visé (rad, absolu), téléportation éventuelle {dx, dz}].
const SCEN = {
  M1: {
    doc: 'repos, départ au pas, virage, marche, course (5,4 m/s, vitesse clavier du web), sprint (7,2), arrêt, pivot sur place',
    seed: 1, dt: [1 / 60],
    plan: [[2.5, 0, 0], [3, 1.4, 0], [2, 1.4, 1.2], [2, 2.4, 1.2], [3, 5.4, 1.2], [2, 5.4, 0.2], [2, 7.2, 0.2], [2, 0, 0.2], [1.2, 0, 2.6], [2, 0, 2.6], [2, 1.0, 2.6]],
  },
  M2: {
    doc: 'images de durée variable (1/30, 1/50, 1/24 s), marche lente, demi-tour, trot de course, déplacement brusque (descente de cheval), repos',
    seed: 7, dt: [1 / 30, 1 / 50, 1 / 24],
    plan: [[1.5, 0, -0.5], [3, 0.8, -0.5], [1.5, 1.6, 2.6], [3, 3.0, 2.6], [1, 0, 2.6, { dx: 1.2, dz: 0 }], [2, 0, 2.6], [3, 2.0, -1.0], [2, 0, -1.0]],
  },
};
const RUNS = [['rider_f', 'M1'], ['rider_f', 'M2'], ['web_classic', 'M1']];

const r9 = (x) => Number(x.toPrecision(12));
const v3 = (v) => [r9(v.x), r9(v.y), r9(v.z)];
const q4 = (q) => [r9(q.x), r9(q.y), r9(q.z), r9(q.w)];

function runScenario(rigName, id) {
  const rig = JSON.parse(readFileSync(join(RIGS_DIR, `${rigName}.json`), 'utf8'));
  const sc = SCEN[id];
  const { group, B, info } = skeleton(rig);
  const st = { phase: 0, speed: 0, t: 0, hair: false, turnRate: 0 };
  const hu = { x: 0, z: 0, heading: sc.plan[0][2], speed: 0, last: null };
  const random = Math.random;
  Math.random = mulberry32(sc.seed);
  const frames = [];
  const inputs = [];
  let t = 0, k = 0;
  try {
    for (const [dur, target, head, jump] of sc.plan) {
      let el = 0;
      if (jump) { hu.x += jump.dx; hu.z += jump.dz; }
      while (el < dur - 1e-9) {
        const dt = sc.dt[k % sc.dt.length];
        el += dt;
        // human.js move()
        if (target > 0.05 || Math.abs(wrapAngle(head - hu.heading)) > 1e-3) hu.heading = dampAngle(hu.heading, head, 12, dt);
        const acc = target > hu.speed ? 14 : 18;
        hu.speed += Math.max(-acc * dt, Math.min(acc * dt, target - hu.speed));
        hu.x += Math.sin(hu.heading) * hu.speed * dt;
        hu.z += Math.cos(hu.heading) * hu.speed * dt;
        hu.heading = wrapAngle(hu.heading);
        // human.js update()
        st.t += dt;
        t = st.t;
        st.speed = hu.speed;
        const dh = wrapAngle(hu.heading - (hu.last ?? hu.heading));
        hu.last = hu.heading;
        st.turnRate = st.turnRate * 0.6 + (dh / dt) * 0.4;
        const W = (st.world ||= { x: 0, z: 0, h: 0, s: 1 });
        W.x = hu.x; W.z = hu.z; W.h = hu.heading; W.s = 1;
        inputs.push([dt, t, hu.speed, st.turnRate, hu.x, hu.z, hu.heading].map((x) => x));
        animateHuman(B, 'walk', st, dt);
        if (k % EVERY === 0) {
          group.updateMatrixWorld(true);
          const P = st._P;
          const fl = st._fl || {};
          frames.push({
            i: k,
            bq: BONES.slice(1).map((n) => q4(B[n].quaternion)),
            hp: v3(B.hips.position),
            j: BONES.map((n) => v3(B[n].getWorldPosition(new THREE.Vector3()))),
            ft: ['l', 'r'].map((s) => v3(P.feet[s].pos)),
            ph: r9(st.phase), on: ['l', 'r'].map((s) => !!(fl[s] && fl[s].on)),
          });
        }
        k++;
      }
    }
  } finally {
    Math.random = random;
  }
  return { rig, info, inputs, frames, sc };
}

const index = { schema: SCHEMA, generator: 'scripts/unreal/export-human-locomotion.mjs', source: 'src/entities/human/anim.js (animateHuman, pose walk)', every: EVERY, heelBack: HEEL_BACK, runs: [] };
const measures = {};
for (const [rigName, id] of RUNS) {
  const { rig, info, inputs, frames, sc } = runScenario(rigName, id);
  const file = `${rigName}-${id}.json`;
  const doc = {
    schema: SCHEMA, rig: rigName, scenario: id, doc: sc.doc, seed: sc.seed, every: EVERY,
    setup: { rest: rig.rest, info: { ...rig.info, heelBack: info.heelBack }, fist: rig.fist, fistR: rig.fistR ?? null, scale: rig.scale },
    bones: BONES,
    // Entrées par image : dt, t, vitesse, turnRate, monde x, z, cap (échelle 1).
    inputs,
    frames,
  };
  emit(join(OUT, file), JSON.stringify(doc) + '\n');
  index.runs.push({ id: `${rigName}-${id}`, file, frames: inputs.length, saved: frames.length });
  measures[`${rigName}-${id}`] = { frames: inputs.length };
}
emit(join(OUT, 'index.json'), JSON.stringify(index, null, 1) + '\n');
emit(DATA, JSON.stringify({ schema: 'strides.human_walk/1', generator: 'scripts/unreal/export-human-locomotion.mjs', doc: 'mesures de marche absentes du rig rider_f : heelBack de skeleton.js rigInfo(\'f\') (recul du talon depuis la cheville, m)', heelBack: HEEL_BACK }, null, 1) + '\n');
if (CHECK && diffs) process.exit(1);
console.log(CHECK ? 'oracle de marche : à jour' : `oracle de marche écrit (${index.runs.map((r) => `${r.id} ${r.frames} images`).join(', ')})`);
