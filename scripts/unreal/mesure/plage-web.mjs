// Lot V2 (semaine 4) : mesure, dans le jeu web (lecture seule), de la mission « Galop sur la plage » (story.js:298-385).
// Mise en place comme runStory (tests/e2e/autopilot.js) jusqu'au départ du compte à rebours (r.timer posé au départ du
// galop, story.js:358-361), puis le galop est MONTÉ par les commandes du joueur (joystick virtuel, entrée « gallop » du
// BOOST), image par image à 1/30 s, sans aucune téléportation : vers chaque anneau puis vers l'Écurie des Dunes.
// Stratégies : « joystick » (joystick à fond, sans BOOST), « boost30 » (BOOST tenu tant que l'endurance dépasse 30 %,
// règle du pilote du web), « boostTenu » (BOOST tenu en permanence, l'épuisement l'interrompt).
// Usage : node --import ./scripts/unreal/pw-chrome.mjs scripts/unreal/mesure/plage-web.mjs http://localhost:<port>/ <sortie.json> [heure]
// Aucun fichier de src/, public/ ou tests/ n'est modifié : autopilot.js est seulement injecté dans la page.
import { chromium } from 'playwright';
import { readFileSync, writeFileSync } from 'node:fs';

const base = process.argv[2] || 'http://localhost:5173/';
const out = process.argv[3] || null;
const hour = process.argv[4] && process.argv[4] !== '-' ? Number(process.argv[4]) : null;
// Points de passage [x, z] : « out » avant le premier anneau, « back » avant l'arrivée à l'écurie (JSON en 5e argument).
const route = process.argv[5] ? JSON.parse(process.argv[5]) : { out: [], back: [] };
const only = process.argv[6] ? process.argv[6].split(',') : null;
const browser = await chromium.launch({ headless: true, args: ['--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist'] });
const ctx = await browser.newContext({ viewport: { width: 844, height: 390 }, isMobile: true, hasTouch: true });
const page = await ctx.newPage();
const errors = [];
page.on('pageerror', (e) => errors.push(`[pageerror] ${e.message}`));
await page.goto(`${base}?autostart`);
await page.waitForFunction(() => window.__game && window.__game.state === 'play', null, { timeout: 240000 });
await page.addScriptTag({ content: readFileSync('tests/e2e/autopilot.js', 'utf8') });
await page.evaluate(() => { window.__auto.stopLoop(); window.__auto.closeCards(); });

const results = [];
for (const strategy of only || ['joystick', 'boost30', 'boostTenu', 'joystick', 'boost30', 'boostTenu']) {
  const r = await page.evaluate(({ strategy, hour, route }) => {
    const g = window.__game, A = window.__auto;
    const DT = 1 / 30;
    A.releaseInput();
    A.closeCards();
    if (g.missions.active) g.missions.abandon();
    A.closeCards();
    const d = g.save.data;
    if (hour !== null) {
      // Même jour pour toutes les répétitions (la marée change d'un jour à l'autre) : mesures reproductibles.
      if (window.__plageDay0 === undefined) window.__plageDay0 = Math.floor(d.gameTime / 86400) + 1;
      d.gameTime = window.__plageDay0 * 86400 + hour * 3600;
      g._tideT = 0;
    }
    g.energy?.sync?.();
    g.energy?.set?.(100);
    d.completed = d.completed.filter((id) => id !== 'plage');
    const def = g.missions.storyList().find((x) => x.id === 'plage');
    for (const q of def.requires || []) if (!d.completed.includes(q)) d.completed.push(q);
    if (d.reputation < 300) d.reputation = 300;
    g.missions.refusedAt = {};
    g.missions.offers = [];
    g.missions.refreshOffers(false);
    const offer = g.missions.offers.find((o) => o.id === 'story:plage');
    if (!offer) return { strategy, error: 'offre absente' };
    for (let k = 0; k < 2; k++) {
      const av = g.missions.availability?.(offer);
      if (!av || av.ok) break;
      if (av.kind === 'fatigue') g.energy.sleep(8);
      else { d.gameTime = (Math.floor(d.gameTime / 86400) + 1) * 86400 + 9 * 3600; g.energy.sync(); }
    }
    g.missions.accept(offer.id);
    const run = g.missions.active;
    if (!run) return { strategy, error: 'mission non acceptée' };
    let failed = null, completed = null;
    const offFail = g.bus.on('mission:fail', () => (failed = document.querySelector('.overlay p')?.textContent || 'fail'));
    const offDone = g.bus.on('mission:complete', ({ result }) => (completed = result));
    // Phase 1 : jusqu'au départ du compte à rebours (rejoindre l'écurie, dialogue, changer de cheval) : pilote du web.
    let guard = 0;
    while (run.timer === null && !failed && g.missions.active === run && guard++ < 3000) {
      const txt = run.text();
      if (g.hud.dialogActive) g.hud.advanceDialog();
      else if (/^Descends/.test(txt)) A.foot();
      else if (/^Monte sur Tornade/.test(txt)) {
        if (g.player.mode === 'foot' && g.player.horse?.name === 'Tornade') A.mount();
        else A.goTo(A.pos(run.step.target), 1);
      } else A.solveStep(run);
      A.tick(1);
    }
    if (run.timer === null) { offFail(); offDone(); return { strategy, error: `compte à rebours non lancé (${run.text()})`, failed }; }
    const h = g.player.horse;
    const timer0 = run.timer;
    let rings = [];
    const start = { x: h.pos.x, z: h.pos.z };
    const horse = { name: h.name, speedMul: h.speedMul, maxStamina: h.maxStamina, stamina: h.stamina };
    const tide = g.tide?.level ?? null;
    // Phase 2 : galop monté aux commandes, image par image.
    let avoidFrames = 0, t = 0, dist = 0, vmax = 0, frames = 0, boostFrames = 0, exhaustedFrames = 0, ringTimes = [], left = null, stopped = false;
    let lastRing = 0;
    const WP = route, wpi = { out: 0, back: 0 };
    const trace = [];
    for (let i = 0; i < 30 * 400 && !failed && !completed && g.missions.active === run; i++) {
      const s = run.step;
      if (g.hud.dialogActive) { g.hud.advanceDialog(); A.releaseInput(); A.tick(1); continue; }
      if (run.timer === null && !stopped) { stopped = true; left = run.data.left; A.releaseInput(); }
      if (stopped) { A.solveStep(run); A.tick(1); continue; }
      let tgt = null;
      if (s?.kind === 'rings' && !rings.length) rings = s.points.map((p) => [+p[0].toFixed(2), +p[1].toFixed(2)]);
      if (s?.kind === 'rings') { const p = s.points[s.ringState.i]; if (p) tgt = { x: p[0], z: p[1] }; if (s.ringState.i !== lastRing) { ringTimes.push(+t.toFixed(3)); lastRing = s.ringState.i; } }
      else if (s?.target) tgt = A.pos(s.target);
      // Détour par des points de passage (contourner l'écurie, comme un joueur) : franchis à moins de 4 m.
      const phase = s?.kind === 'rings' ? (s.ringState.i === 0 ? 'out' : null) : s?.target ? 'back' : null;
      const wps = phase ? WP[phase] : [];
      while (phase && wpi[phase] < wps.length && Math.hypot(wps[wpi[phase]][0] - h.pos.x, wps[wpi[phase]][1] - h.pos.z) < 4) wpi[phase]++;
      if (phase && wpi[phase] < wps.length) tgt = { x: wps[wpi[phase]][0], z: wps[wpi[phase]][1] };
      if (tgt) {
        // Évitement local, comme un joueur qui voit l'obstacle : si un obstacle infranchissable (poste de secours,
        // mât de parasol, cabine) est sur la ligne dans les 10 m, on vise 40° à côté, du côté opposé à l'obstacle.
        let dx = tgt.x - h.pos.x, dz = tgt.z - h.pos.z;
        const dl = Math.hypot(dx, dz) || 1;
        const ux = dx / dl, uz = dz / dl;
        let side = 0;
        for (let k = 2; k <= Math.min(10, dl) && !side; k++) {
          const px = h.pos.x + ux * k, pz = h.pos.z + uz * k;
          g.colliders.query(px, pz, 2, (col) => {
            if (side || col.top !== Infinity) return;
            const cx = col.x - h.pos.x, cz = col.z - h.pos.z;
            const along = cx * ux + cz * uz, perp = cx * uz - cz * ux;
            if (along > 0 && Math.abs(perp) < col.bound + h.radius + 0.6) side = perp >= 0 ? -1 : 1;
          });
        }
        if (side) { const a = 0.7 * side, c = Math.cos(a), sn = Math.sin(a); const rx = ux * c + uz * sn, rz = -ux * sn + uz * c; dx = rx; dz = rz; avoidFrames++; }
        A.steer(dx, dz, 1);
      }
      const boost = strategy === 'boostTenu' || (strategy === 'boost30' && h.stamina > h.maxStamina * 0.3);
      if (boost) g.input.held.add('gallop'); else g.input.held.delete('gallop');
      if (boost && !h.exhausted) boostFrames++;
      if (h.exhausted) exhaustedFrames++;
      const px = h.pos.x, pz = h.pos.z;
      A.tick(1);
      frames++;
      if (run.timer !== null) t += DT;
      dist += Math.hypot(h.pos.x - px, h.pos.z - pz);
      vmax = Math.max(vmax, h.speed);
      if (frames % 90 === 1) trace.push([+t.toFixed(1), +h.pos.x.toFixed(1), +h.pos.z.toFixed(1), +h.speed.toFixed(2), s?.kind || 'custom', s?.ringState?.i ?? -1, g.player.mode, g.player.horse === h]);
    }
    A.releaseInput();
    for (let i = 0; i < 300 && !failed && !completed && g.missions.active === run; i++) { A.solveStep(run); A.tick(1); }
    offFail();
    offDone();
    if (g.missions.active === run) g.missions.abandon();
    A.closeCards();
    const L = (pts) => pts.reduce((s, p, i) => (i ? s + Math.hypot(p[0] - pts[i - 1][0], p[1] - pts[i - 1][1]) : 0), 0);
    const barn = [500, -290];
    return {
      strategy, horse, tide, timer0, start, rings,
      traceLen: +L([[start.x, start.z], ...rings, barn]).toFixed(2),
      baseLen: +L([barn, ...rings, barn]).toFixed(2),
      used: left !== null ? +(timer0 - left).toFixed(3) : null, left: left !== null ? +left.toFixed(3) : null,
      t: +t.toFixed(3), dist: +dist.toFixed(2), vmax: +vmax.toFixed(3), frames, avoidFrames, boostFrames, exhaustedFrames, ringTimes,
      ok: !!completed, failed, trace, stars: completed?.stars ?? null,
    };
  }, { strategy, hour, route });
  console.log(JSON.stringify(r));
  results.push(r);
}
console.log('ERRORS', errors.length ? errors.join('\n') : 'none');
if (out) writeFileSync(out, JSON.stringify({ base, hour, route, results, errors }, null, 1));
await browser.close();
