// Jalon J5 (correction) : flaques de lumière des lampadaires du web (world.js lamp() : _lampPools, sous la lanterne décalée
// de 0,75 m, 0,16 m au-dessus du sol ; _buildLampPools : disques additifs de 11 m au dégradé radial). Construit le World du
// jeu tel quel (comme world-export.js) et rend les positions ; ne modifie rien dans src/.
import * as THREE from 'three';

const { World } = await import('/src/world/world.js');
const { Colliders } = await import('/src/world/colliders.js');
const scene = new THREE.Scene();
const world = new World(scene, new Colliders());
await world.build(() => {});
window.__lampes = {
  pools: (world._lampPools || []).map(([x, y, z]) => [x, y, z]),
  size: 11,
  gradient: [
    [0, 255, 222, 170, 1],
    [0.3, 255, 205, 140, 0.6],
    [1, 255, 190, 120, 0],
  ],
};
window.__lampesReady = true;
document.getElementById('log').textContent = `${window.__lampes.pools.length} flaques`;
